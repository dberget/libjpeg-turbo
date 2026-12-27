/*
 * RGB-to-YCbCr Color Conversion (Arm Neon)
 *
 * Copyright (C) 2020, Arm Limited.
 * Copyright (C) 2020, 2024-2025, D. R. Commander.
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


/* RGB -> YCbCr conversion constants */

#define F_0_298  19595
#define F_0_587  38470
#define F_0_113  7471
#define F_0_168  11059
#define F_0_331  21709
#define F_0_500  32768
#define F_0_418  27439
#define F_0_081  5329

ALIGN(16) static const uint16_t jsimd_rgb_ycc_neon_consts[] = {
  F_0_298, F_0_587, F_0_113, F_0_168,
  F_0_331, F_0_500, F_0_418, F_0_081
};


/* Include inline routines for colorspace extensions. */

#if SIMD_ARCHITECTURE == ARM64
#include "aarch64/jccolext-neon.c"
#else
#include "aarch32/jccolext-neon.c"
#endif
#undef RGB_RED
#undef RGB_GREEN
#undef RGB_BLUE
#undef RGB_PIXELSIZE

#define RGB_RED  EXT_RGB_RED
#define RGB_GREEN  EXT_RGB_GREEN
#define RGB_BLUE  EXT_RGB_BLUE
#define RGB_PIXELSIZE  EXT_RGB_PIXELSIZE
#define jsimd_rgb_ycc_convert_neon  jsimd_extrgb_ycc_convert_neon
#if SIMD_ARCHITECTURE == ARM64
#include "aarch64/jccolext-neon.c"
#else
#include "aarch32/jccolext-neon.c"
#endif
#undef RGB_RED
#undef RGB_GREEN
#undef RGB_BLUE
#undef RGB_PIXELSIZE
#undef jsimd_rgb_ycc_convert_neon

/* Fork-specific RGBX/RGBA path.  Adapted from Ouro's rgbx-ycc loop. */
#if SIMD_ARCHITECTURE == ARM64 && defined(__AARCH64EL__) && !defined(WITH_SIMDE)

/* With u = R - G and v = B - G, the correction to G in Y is
 *   19595*u + 7471*v = 256*21*u + 241*(59*u + 31*v)
 * in units of 1/65536.  |t| <= 22950, and SQDMULH computes floor(241*t/256).
 * Rounding the result right by 8 bits gives the exact correction to G.
 */
static INLINE int16x8_t
rgbx_y_delta(int16x8_t u, int16x8_t v)
{
  int16x8_t t = vmlaq_n_s16(vmulq_n_s16(u, 59), v, 31);

  return vmlaq_n_s16(vqdmulhq_n_s16(t, 30848), u, 21);
}


/* For Cb, average B with 255 - G - floor(11059*u/32768), rounding up.
 * This is exactly the standard chroma bias of (128 << 16) + 32767.
 * G plus the floored term is a weighted mean in [0, 255], so the byte
 * subtraction works modulo 256.  Cr uses R and 5329*v in the same way.
 */
static INLINE uint8x16_t
rgbx_chroma(uint8x16_t c, uint8x16_t inv_g, int16x8_t lo, int16x8_t hi)
{
  uint8x16_t delta = vuzp1q_u8(vreinterpretq_u8_s16(lo),
                                vreinterpretq_u8_s16(hi));

  return vrhaddq_u8(c, vsubq_u8(inv_g, delta));
}


static INLINE uint8x16x3_t
rgbx_ycc16(uint8x16_t red, uint8x16_t green, uint8x16_t blue)
{
  uint8x16_t inv_g = vmvnq_u8(green);
  uint8x8_t g = vget_low_u8(green);
  int16x8_t u0 = vreinterpretq_s16_u16(vsubl_u8(vget_low_u8(red), g));
  int16x8_t u1 = vreinterpretq_s16_u16(vsubl_high_u8(red, green));
  int16x8_t v0 = vreinterpretq_s16_u16(vsubl_u8(vget_low_u8(blue), g));
  int16x8_t v1 = vreinterpretq_s16_u16(vsubl_high_u8(blue, green));
  int16x8_t y0 = rgbx_y_delta(u0, v0);
  int16x8_t y1 = rgbx_y_delta(u1, v1);
  int8x16_t dy = vrshrn_high_n_s16(vrshrn_n_s16(y0, 8), y1, 8);
  uint8x16x3_t out;

  out.val[0] = vaddq_u8(green, vreinterpretq_u8_s8(dy));
  out.val[1] = rgbx_chroma(blue, inv_g, vqdmulhq_n_s16(u0, F_0_168),
                           vqdmulhq_n_s16(u1, F_0_168));
  out.val[2] = rgbx_chroma(red, inv_g, vqdmulhq_n_s16(v0, F_0_081),
                           vqdmulhq_n_s16(v1, F_0_081));
  return out;
}


static INLINE void
rgbx_ycc_block(const uint8_t *src, uint8_t *dst[3], size_t i)
{
  uint8x16x4_t in = vld4q_u8(src + 4 * i);
  uint8x16x3_t out = rgbx_ycc16(in.val[0], in.val[1], in.val[2]);

  for (int k = 0; k < 3; k++)
    vst1q_u8(dst[k] + i, out.val[k]);
}


HIDDEN void
jsimd_extrgbx_ycc_convert_neon(JDIMENSION image_width, JSAMPARRAY input_buf,
                               JSAMPIMAGE output_buf, JDIMENSION output_row,
                               int num_rows)
{
  size_t width = image_width;

  while (num_rows-- > 0) {
    const uint8_t *src = *input_buf++;
    uint8_t *dst[3] = { output_buf[0][output_row], output_buf[1][output_row],
                        output_buf[2][output_row] };

    output_row++;

    /* Overlap the last group so every load and store stays in the row. */
    if (width >= 16) {
      size_t last = width - 16;

      for (size_t i = 0; i < last; i += 16)
        rgbx_ycc_block(src, dst, i);
      rgbx_ycc_block(src, dst, last);
    } else if (width >= 8) {
      const uint8_t *end = src + 4 * (width - 8);
      uint8x8x4_t a = vld4_u8(src), b = vld4_u8(end);
      uint8x16x3_t out = rgbx_ycc16(vcombine_u8(a.val[0], b.val[0]),
                                    vcombine_u8(a.val[1], b.val[1]),
                                    vcombine_u8(a.val[2], b.val[2]));

      for (int k = 0; k < 3; k++) {
        vst1_u8(dst[k], vget_low_u8(out.val[k]));
        vst1_u8(dst[k] + width - 8, vget_high_u8(out.val[k]));
      }
    } else if (width >= 4) {
      uint8_t buf[32];
      uint8x8x4_t in;
      uint8x16x3_t out;

      /* Pack the first and last four pixels into one eight-pixel load. */
      memcpy(buf, src, 16);
      memcpy(buf + 16, src + 4 * (width - 4), 16);
      in = vld4_u8(buf);
      out = rgbx_ycc16(vcombine_u8(in.val[0], in.val[0]),
                       vcombine_u8(in.val[1], in.val[1]),
                       vcombine_u8(in.val[2], in.val[2]));

      for (int k = 0; k < 3; k++) {
        memcpy(dst[k], &out.val[k], 4);
        memcpy(dst[k] + width - 4, (const uint8_t *)&out.val[k] + 4, 4);
      }
    } else {
      for (size_t i = 0; i < width; i++, src += 4) {
        int r = src[0], g = src[1], b = src[2];
        int bias = (128 << 16) + 32767;

        dst[0][i] = (F_0_298 * r + F_0_587 * g + F_0_113 * b + 32768) >> 16;
        dst[1][i] = (F_0_500 * b - F_0_168 * r - F_0_331 * g + bias) >> 16;
        dst[2][i] = (F_0_500 * r - F_0_418 * g - F_0_081 * b + bias) >> 16;
      }
    }
  }
}

#else
#define RGB_RED  EXT_RGBX_RED
#define RGB_GREEN  EXT_RGBX_GREEN
#define RGB_BLUE  EXT_RGBX_BLUE
#define RGB_PIXELSIZE  EXT_RGBX_PIXELSIZE
#define jsimd_rgb_ycc_convert_neon  jsimd_extrgbx_ycc_convert_neon
#if SIMD_ARCHITECTURE == ARM64
#include "aarch64/jccolext-neon.c"
#else
#include "aarch32/jccolext-neon.c"
#endif
#undef RGB_RED
#undef RGB_GREEN
#undef RGB_BLUE
#undef RGB_PIXELSIZE
#undef jsimd_rgb_ycc_convert_neon
#endif

#define RGB_RED  EXT_BGR_RED
#define RGB_GREEN  EXT_BGR_GREEN
#define RGB_BLUE  EXT_BGR_BLUE
#define RGB_PIXELSIZE  EXT_BGR_PIXELSIZE
#define jsimd_rgb_ycc_convert_neon  jsimd_extbgr_ycc_convert_neon
#if SIMD_ARCHITECTURE == ARM64
#include "aarch64/jccolext-neon.c"
#else
#include "aarch32/jccolext-neon.c"
#endif
#undef RGB_RED
#undef RGB_GREEN
#undef RGB_BLUE
#undef RGB_PIXELSIZE
#undef jsimd_rgb_ycc_convert_neon

#define RGB_RED  EXT_BGRX_RED
#define RGB_GREEN  EXT_BGRX_GREEN
#define RGB_BLUE  EXT_BGRX_BLUE
#define RGB_PIXELSIZE  EXT_BGRX_PIXELSIZE
#define jsimd_rgb_ycc_convert_neon  jsimd_extbgrx_ycc_convert_neon
#if SIMD_ARCHITECTURE == ARM64
#include "aarch64/jccolext-neon.c"
#else
#include "aarch32/jccolext-neon.c"
#endif
#undef RGB_RED
#undef RGB_GREEN
#undef RGB_BLUE
#undef RGB_PIXELSIZE
#undef jsimd_rgb_ycc_convert_neon

#define RGB_RED  EXT_XBGR_RED
#define RGB_GREEN  EXT_XBGR_GREEN
#define RGB_BLUE  EXT_XBGR_BLUE
#define RGB_PIXELSIZE  EXT_XBGR_PIXELSIZE
#define jsimd_rgb_ycc_convert_neon  jsimd_extxbgr_ycc_convert_neon
#if SIMD_ARCHITECTURE == ARM64
#include "aarch64/jccolext-neon.c"
#else
#include "aarch32/jccolext-neon.c"
#endif
#undef RGB_RED
#undef RGB_GREEN
#undef RGB_BLUE
#undef RGB_PIXELSIZE
#undef jsimd_rgb_ycc_convert_neon

#define RGB_RED  EXT_XRGB_RED
#define RGB_GREEN  EXT_XRGB_GREEN
#define RGB_BLUE  EXT_XRGB_BLUE
#define RGB_PIXELSIZE  EXT_XRGB_PIXELSIZE
#define jsimd_rgb_ycc_convert_neon  jsimd_extxrgb_ycc_convert_neon
#if SIMD_ARCHITECTURE == ARM64
#include "aarch64/jccolext-neon.c"
#else
#include "aarch32/jccolext-neon.c"
#endif
#undef RGB_RED
#undef RGB_GREEN
#undef RGB_BLUE
#undef RGB_PIXELSIZE
#undef jsimd_rgb_ycc_convert_neon
