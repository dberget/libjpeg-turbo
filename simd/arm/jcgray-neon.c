/*
 * RGB-to-Grayscale Color Conversion (Arm Neon)
 *
 * Copyright (C) 2020, Arm Limited.
 * Copyright (C) 2024-2025, D. R. Commander.
 *
 * This software is provided 'as-is', without any express or implied
 * warranty.  In no event will the authors be held liable for any damages
 * arising from the use of this software.
 *
 * Permission is granted to anyone to use this software for any purpose,
 * including commercial applications, and to alter it and redistribute it
 * freely, subject to the following restrictions:
 *
 * 1. The origin of this software must not be misrepresented; you must not
 *    claim that you wrote the original software. If you use this software
 *    in a product, an acknowledgment in the product documentation would be
 *    appreciated but is not required.
 * 2. Altered source versions must be plainly marked as such, and must not be
 *    misrepresented as being the original software.
 * 3. This notice may not be removed or altered from any source distribution.
 */

#include "../jsimdint.h"
#include "align.h"
#include "neon-compat.h"


/* RGB -> Grayscale conversion constants */

#define F_0_298  19595
#define F_0_587  38470
#define F_0_113  7471


#if SIMD_ARCHITECTURE == ARM64 && defined(__AARCH64EL__) && !defined(WITH_SIMDE)
#include "rgb-luma.h"

static INLINE uint8x16_t
rgb_luma16(uint8x16_t red, uint8x16_t green, uint8x16_t blue)
{
  uint8x8_t g = vget_low_u8(green);
  int16x8_t u0 = vreinterpretq_s16_u16(vsubl_u8(vget_low_u8(red), g));
  int16x8_t u1 = vreinterpretq_s16_u16(vsubl_high_u8(red, green));
  int16x8_t v0 = vreinterpretq_s16_u16(vsubl_u8(vget_low_u8(blue), g));
  int16x8_t v1 = vreinterpretq_s16_u16(vsubl_high_u8(blue, green));
  int16x8_t y0 = rgbx_y_delta(u0, v0);
  int16x8_t y1 = rgbx_y_delta(u1, v1);
  int8x16_t dy = vrshrn_high_n_s16(vrshrn_n_s16(y0, 8), y1, 8);

  return vaddq_u8(green, vreinterpretq_u8_s8(dy));
}
#endif

/* Include inline routines for colorspace extensions. */

#include "jcgryext-neon.c"
#undef RGB_RED
#undef RGB_GREEN
#undef RGB_BLUE
#undef RGB_PIXELSIZE

#define RGB_RED  EXT_RGB_RED
#define RGB_GREEN  EXT_RGB_GREEN
#define RGB_BLUE  EXT_RGB_BLUE
#define RGB_PIXELSIZE  EXT_RGB_PIXELSIZE
#define jsimd_rgb_gray_convert_neon  jsimd_extrgb_gray_convert_neon
#include "jcgryext-neon.c"
#undef RGB_RED
#undef RGB_GREEN
#undef RGB_BLUE
#undef RGB_PIXELSIZE
#undef jsimd_rgb_gray_convert_neon

/* Fork-specific RGBX/RGBA path.  Only use UDOT if the compiler target
 * guarantees it.  Baseline AArch64 builds retain the generic Neon routine.
 */
#if defined(__AARCH64EL__) && defined(__ARM_FEATURE_DOTPROD) && \
    !defined(WITH_SIMDE)

/* The JPEG coefficients are 0x4c8b, 0x9646, 0x1d2f.  In each 32-bit
 * lane, dot the four input bytes with their low and high digits separately.
 * X has zero weight.  The bias of 128 in hi represents 32768 before the
 * shift.  hi + (lo >> 8) is at most 65408, so byte 1 is the exact result.
 */
static INLINE uint32x4_t
rgbx_gray4(const uint8_t *src)
{
  uint8x16_t rgbx = vld1q_u8(src);
  uint8x16_t low = vreinterpretq_u8_u32(vdupq_n_u32(0x002f468b));
  uint8x16_t high = vreinterpretq_u8_u32(vdupq_n_u32(0x001d964c));
  uint32x4_t lo = vdotq_u32(vdupq_n_u32(0), rgbx, low);
  uint32x4_t hi = vdotq_u32(vdupq_n_u32(128), rgbx, high);

  return vsraq_n_u32(hi, lo, 8);
}

static INLINE uint16x8_t
rgbx_gray8(const uint8_t *src)
{
  return vuzp1q_u16(vreinterpretq_u16_u32(rgbx_gray4(src)),
                    vreinterpretq_u16_u32(rgbx_gray4(src + 16)));
}

static INLINE void
rgbx_gray16(const uint8_t *src, uint8_t *dst)
{
  vst1q_u8(dst, vuzp2q_u8(vreinterpretq_u8_u16(rgbx_gray8(src)),
                          vreinterpretq_u8_u16(rgbx_gray8(src + 32))));
}

HIDDEN void
jsimd_extrgbx_gray_convert_neon(JDIMENSION image_width, JSAMPARRAY input_buf,
                               JSAMPIMAGE output_buf, JDIMENSION output_row,
                               int num_rows)
{
  size_t width = image_width;

  while (num_rows-- > 0) {
    const uint8_t *src = *input_buf++;
    uint8_t *dst = output_buf[0][output_row++];

    /* An overlapping final group stays inside both rows and produces
     * identical bytes wherever it meets the preceding group.
     */
    if (width >= 16) {
      size_t i = 0;

      for (; i + 64 <= width; i += 64) {
        for (size_t j = 0; j < 64; j += 16)
          rgbx_gray16(src + 4 * (i + j), dst + i + j);
      }
      if (i == width)
        continue;
      for (; i < width - 16; i += 16)
        rgbx_gray16(src + 4 * i, dst + i);
      rgbx_gray16(src + 4 * (width - 16), dst + width - 16);
    } else if (width >= 8) {
      const uint8_t *last = src + 4 * (width - 8);
      uint8x16_t y = vuzp2q_u8(vreinterpretq_u8_u16(rgbx_gray8(src)),
                               vreinterpretq_u8_u16(rgbx_gray8(last)));

      vst1_u8(dst, vget_low_u8(y));
      vst1_u8(dst + width - 8, vget_high_u8(y));
    } else if (width >= 4) {
      const uint8_t *last = src + 4 * (width - 4);
      uint16x8_t v = vuzp1q_u16(vreinterpretq_u16_u32(rgbx_gray4(src)),
                                vreinterpretq_u16_u32(rgbx_gray4(last)));
      uint8x8_t y = vshrn_n_u16(v, 8);

      memcpy(dst, &y, 4);
      memcpy(dst + width - 4, (const uint8_t *)&y + 4, 4);
    } else {
      for (size_t i = 0; i < width; i++, src += 4)
        dst[i] = (F_0_298 * src[0] + F_0_587 * src[1] + F_0_113 * src[2] +
                  32768) >> 16;
    }
  }
}

#else
#define RGB_RED  EXT_RGBX_RED
#define RGB_GREEN  EXT_RGBX_GREEN
#define RGB_BLUE  EXT_RGBX_BLUE
#define RGB_PIXELSIZE  EXT_RGBX_PIXELSIZE
#define jsimd_rgb_gray_convert_neon  jsimd_extrgbx_gray_convert_neon
#include "jcgryext-neon.c"
#undef RGB_RED
#undef RGB_GREEN
#undef RGB_BLUE
#undef RGB_PIXELSIZE
#undef jsimd_rgb_gray_convert_neon
#endif

#define RGB_RED  EXT_BGR_RED
#define RGB_GREEN  EXT_BGR_GREEN
#define RGB_BLUE  EXT_BGR_BLUE
#define RGB_PIXELSIZE  EXT_BGR_PIXELSIZE
#define jsimd_rgb_gray_convert_neon  jsimd_extbgr_gray_convert_neon
#include "jcgryext-neon.c"
#undef RGB_RED
#undef RGB_GREEN
#undef RGB_BLUE
#undef RGB_PIXELSIZE
#undef jsimd_rgb_gray_convert_neon

#define RGB_RED  EXT_BGRX_RED
#define RGB_GREEN  EXT_BGRX_GREEN
#define RGB_BLUE  EXT_BGRX_BLUE
#define RGB_PIXELSIZE  EXT_BGRX_PIXELSIZE
#define jsimd_rgb_gray_convert_neon  jsimd_extbgrx_gray_convert_neon
#include "jcgryext-neon.c"
#undef RGB_RED
#undef RGB_GREEN
#undef RGB_BLUE
#undef RGB_PIXELSIZE
#undef jsimd_rgb_gray_convert_neon

#define RGB_RED  EXT_XBGR_RED
#define RGB_GREEN  EXT_XBGR_GREEN
#define RGB_BLUE  EXT_XBGR_BLUE
#define RGB_PIXELSIZE  EXT_XBGR_PIXELSIZE
#define jsimd_rgb_gray_convert_neon  jsimd_extxbgr_gray_convert_neon
#include "jcgryext-neon.c"
#undef RGB_RED
#undef RGB_GREEN
#undef RGB_BLUE
#undef RGB_PIXELSIZE
#undef jsimd_rgb_gray_convert_neon

#define RGB_RED  EXT_XRGB_RED
#define RGB_GREEN  EXT_XRGB_GREEN
#define RGB_BLUE  EXT_XRGB_BLUE
#define RGB_PIXELSIZE  EXT_XRGB_PIXELSIZE
#define jsimd_rgb_gray_convert_neon  jsimd_extxrgb_gray_convert_neon
#include "jcgryext-neon.c"
#undef RGB_RED
#undef RGB_GREEN
#undef RGB_BLUE
#undef RGB_PIXELSIZE
#undef jsimd_rgb_gray_convert_neon
