/*
 * YCbCr-to-RGB/RGB565 Color Conversion (Arm Neon)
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


/* YCbCr -> RGB conversion constants */

#define F_0_344  11277  /* 0.3441467 = 11277 * 2^-15 */
#define F_0_714  23401  /* 0.7141418 = 23401 * 2^-15 */
#define F_1_402  22971  /* 1.4020386 = 22971 * 2^-14 */
#define F_1_772  29033  /* 1.7720337 = 29033 * 2^-14 */

ALIGN(16) static const int16_t jsimd_ycc_rgb_convert_neon_consts[] = {
  -F_0_344, F_0_714, F_1_402, F_1_772
};


#if SIMD_ARCHITECTURE == ARM64 && defined(__AARCH64EL__) && !defined(WITH_SIMDE)
/* Fork: share the unrounded channels between RGB565 and byte outputs. */
static INLINE void
ycc_channels8(uint8x8_t y, uint8x8_t cb, uint8x8_t cr, int16x8_t *r,
              int16x8_t *g64, int16x8_t *b)
{
  /* With b = Cb - 128 and r = Cr - 128, use 91880*r and 116130*b
   * divided by 65536.  91880 and 91881 round identically for all r.
   */
  uint16x8_t r4 = vmlal_u8(vdupq_n_u16((uint16_t)-512), cr, vdup_n_u8(4));
  uint16x8_t b3 = vmlal_u8(vdupq_n_u16((uint16_t)-384), cb, vdup_n_u8(3));
  int16x8_t dr = vqrdmulhq_n_s16(vreinterpretq_s16_u16(r4), 11485);
  int16x8_t db = vqrdmulhq_n_s16(vreinterpretq_s16_u16(b3), 19355);
  int16x8_t red = vreinterpretq_s16_u16(vaddw_u8(vreinterpretq_u16_s16(dr), y));
  int16x8_t blue = vreinterpretq_s16_u16(vaddw_u8(vreinterpretq_u16_s16(db), y));

  /* 64*G before rounding is 64*Y + 84*r - 20048*(36*b + 212*r)/32768.
   * The inner floor drops only bits discarded by the final shift.
   * |36*b + 212*r| <= 31744.  Fold centering and rounding into the
   * starting values of the two unsigned multiply-accumulate chains.
   */
  uint16x8_t t = vmlal_u8(vdupq_n_u16((uint16_t)-31744), cb, vdup_n_u8(36));
  uint16x8_t h = vmlal_u8(vdupq_n_u16((uint16_t)-10720), y, vdup_n_u8(64));
  int16x8_t green;

  t = vmlal_u8(t, cr, vdup_n_u8(212));
  h = vmlal_u8(h, cr, vdup_n_u8(84));
  green = vaddq_s16(vreinterpretq_s16_u16(h),
                    vqdmulhq_n_s16(vreinterpretq_s16_u16(t), -20048));
  *r = red;
  *g64 = green;
  *b = blue;
}


static INLINE uint16x8_t
ycc_565(uint8x8_t y, uint8x8_t cb, uint8x8_t cr)
{
  int16x8_t red, green, blue;
  uint16x8_t packed;

  /* Fork: green already includes rounding and six fractional bits.
   * SRI keeps only its top six bits, so a shift by two suffices.
   */
  ycc_channels8(y, cb, cr, &red, &green, &blue);
  packed = vsriq_n_u16(vqshluq_n_s16(red, 8), vqshluq_n_s16(green, 2), 5);
  return vsriq_n_u16(packed, vqshluq_n_s16(blue, 8), 11);
}


/* Eight pixels in two tables.  The first holds R then B, the second
 * holds opaque alpha then G.  TBL2 can emit any four-byte layout.
 */
static INLINE uint8x16x2_t
ycc_rgbx8(uint8x8_t y, uint8x8_t cb, uint8x8_t cr)
{
  int16x8_t red, green, blue;
  uint8x16x2_t table;

  ycc_channels8(y, cb, cr, &red, &green, &blue);
  table.val[0] = vqmovun_high_s16(vqmovun_s16(red), blue);
  table.val[1] = vqshrun_high_n_s16(vdup_n_u8(255), green, 6);
  return table;
}


/* Fork: drop the opaque byte when emitting packed RGB or BGR. */
static INLINE void
ycc_store3(uint8x8_t y, uint8x8_t cb, uint8x8_t cr, uint8_t *dst,
           uint8x16_t first, uint8x8_t last)
{
  uint8x16x2_t table = ycc_rgbx8(y, cb, cr);

  vst1q_u8(dst, vqtbl2q_u8(table, first));
  vst1_u8(dst + 16, vqtbl2_u8(table, last));
}
#endif


/* Include inline routines for colorspace extensions. */

#include "jdcolext-neon.c"
#undef RGB_RED
#undef RGB_GREEN
#undef RGB_BLUE
#undef RGB_PIXELSIZE

#define RGB_RED  EXT_RGB_RED
#define RGB_GREEN  EXT_RGB_GREEN
#define RGB_BLUE  EXT_RGB_BLUE
#define RGB_PIXELSIZE  EXT_RGB_PIXELSIZE
#define jsimd_ycc_rgb_convert_neon  jsimd_ycc_extrgb_convert_neon
#include "jdcolext-neon.c"
#undef RGB_RED
#undef RGB_GREEN
#undef RGB_BLUE
#undef RGB_PIXELSIZE
#undef jsimd_ycc_rgb_convert_neon

/* Fork-specific AArch64 paths from the Ouro ycc-rgbx experiment. */
#if SIMD_ARCHITECTURE == ARM64 && defined(__AARCH64EL__) && !defined(WITH_SIMDE)

static INLINE void
ycc_store8(const uint8_t *y, const uint8_t *cb, const uint8_t *cr,
           uint8_t *dst, uint8x16_t first, uint8x16_t last)
{
  uint8x16x2_t table = ycc_rgbx8(vld1_u8(y), vld1_u8(cb), vld1_u8(cr));

  vst1q_u8(dst, vqtbl2q_u8(table, first));
  vst1q_u8(dst + 16, vqtbl2q_u8(table, last));
}


static INLINE void
ycc_store16(const uint8_t *y, const uint8_t *cb, const uint8_t *cr,
            uint8_t *dst, uint8x16_t first, uint8x16_t last)
{
  uint8x16_t v = vld1q_u8(y), b = vld1q_u8(cb), r = vld1q_u8(cr);
  uint8x16x2_t lo = ycc_rgbx8(vget_low_u8(v), vget_low_u8(b), vget_low_u8(r));
  uint8x16x2_t hi = ycc_rgbx8(vget_high_u8(v), vget_high_u8(b), vget_high_u8(r));

  vst1q_u8(dst, vqtbl2q_u8(lo, first));
  vst1q_u8(dst + 16, vqtbl2q_u8(lo, last));
  vst1q_u8(dst + 32, vqtbl2q_u8(hi, first));
  vst1q_u8(dst + 48, vqtbl2q_u8(hi, last));
}


static void
ycc_to_four(JDIMENSION output_width, JSAMPIMAGE input_buf,
            JDIMENSION input_row, JSAMPARRAY output_buf, int num_rows,
            uint8x16_t first, uint8x16_t last)
{
  size_t width = output_width;

  while (num_rows-- > 0) {
    const uint8_t *y = input_buf[0][input_row];
    const uint8_t *cb = input_buf[1][input_row];
    const uint8_t *cr = input_buf[2][input_row];
    uint8_t *dst = *output_buf++;

    input_row++;
    if (width >= 16) {
      size_t end = width - 16;

      /* Overlap the last group to stay inside the input and output rows. */
      for (size_t i = 0; i < end; i += 16)
        ycc_store16(y + i, cb + i, cr + i, dst + 4 * i, first, last);
      ycc_store16(y + end, cb + end, cr + end, dst + 4 * end, first, last);
    } else if (width >= 8) {
      size_t end = width - 8;

      ycc_store8(y, cb, cr, dst, first, last);
      if (end)
        ycc_store8(y + end, cb + end, cr + end, dst + 4 * end, first, last);
    } else if (width >= 4) {
      size_t end = width - 4;
      uint8_t tmp[3][8];
      uint8x16x2_t table;

      memcpy(tmp[0], y, 4);
      memcpy(tmp[0] + 4, y + end, 4);
      memcpy(tmp[1], cb, 4);
      memcpy(tmp[1] + 4, cb + end, 4);
      memcpy(tmp[2], cr, 4);
      memcpy(tmp[2] + 4, cr + end, 4);
      table = ycc_rgbx8(vld1_u8(tmp[0]), vld1_u8(tmp[1]), vld1_u8(tmp[2]));
      vst1q_u8(dst, vqtbl2q_u8(table, first));
      vst1q_u8(dst + 4 * end, vqtbl2q_u8(table, last));
    } else {
      for (size_t i = 0; i < width; i++) {
        uint8x16x2_t table = ycc_rgbx8(vdup_n_u8(y[i]), vdup_n_u8(cb[i]),
                                       vdup_n_u8(cr[i]));
        uint8x16_t pixel = vqtbl2q_u8(table, first);

        memcpy(dst + 4 * i, &pixel, 4);
      }
    }
  }
}


HIDDEN void
jsimd_ycc_extrgbx_convert_neon(JDIMENSION output_width, JSAMPIMAGE input_buf,
                               JDIMENSION input_row, JSAMPARRAY output_buf,
                               int num_rows)
{
  const uint8x16_t first = { 0,24,8,16, 1,25,9,16, 2,26,10,16, 3,27,11,16 };
  const uint8x16_t last = { 4,28,12,16, 5,29,13,16, 6,30,14,16, 7,31,15,16 };

  ycc_to_four(output_width, input_buf, input_row, output_buf, num_rows,
              first, last);
}


HIDDEN void
jsimd_ycc_extbgrx_convert_neon(JDIMENSION output_width, JSAMPIMAGE input_buf,
                               JDIMENSION input_row, JSAMPARRAY output_buf,
                               int num_rows)
{
  const uint8x16_t first = { 8,24,0,16, 9,25,1,16, 10,26,2,16, 11,27,3,16 };
  const uint8x16_t last = { 12,28,4,16, 13,29,5,16, 14,30,6,16, 15,31,7,16 };

  ycc_to_four(output_width, input_buf, input_row, output_buf, num_rows,
              first, last);
}


HIDDEN void
jsimd_ycc_extxbgr_convert_neon(JDIMENSION output_width, JSAMPIMAGE input_buf,
                               JDIMENSION input_row, JSAMPARRAY output_buf,
                               int num_rows)
{
  const uint8x16_t first = { 16,8,24,0, 16,9,25,1, 16,10,26,2, 16,11,27,3 };
  const uint8x16_t last = { 16,12,28,4, 16,13,29,5, 16,14,30,6, 16,15,31,7 };

  ycc_to_four(output_width, input_buf, input_row, output_buf, num_rows,
              first, last);
}


HIDDEN void
jsimd_ycc_extxrgb_convert_neon(JDIMENSION output_width, JSAMPIMAGE input_buf,
                               JDIMENSION input_row, JSAMPARRAY output_buf,
                               int num_rows)
{
  const uint8x16_t first = { 16,0,24,8, 16,1,25,9, 16,2,26,10, 16,3,27,11 };
  const uint8x16_t last = { 16,4,28,12, 16,5,29,13, 16,6,30,14, 16,7,31,15 };

  ycc_to_four(output_width, input_buf, input_row, output_buf, num_rows,
              first, last);
}


#else
#define RGB_RED  EXT_RGBX_RED
#define RGB_GREEN  EXT_RGBX_GREEN
#define RGB_BLUE  EXT_RGBX_BLUE
#define RGB_ALPHA  3
#define RGB_PIXELSIZE  EXT_RGBX_PIXELSIZE
#define jsimd_ycc_rgb_convert_neon  jsimd_ycc_extrgbx_convert_neon
#include "jdcolext-neon.c"
#undef RGB_RED
#undef RGB_GREEN
#undef RGB_BLUE
#undef RGB_ALPHA
#undef RGB_PIXELSIZE
#undef jsimd_ycc_rgb_convert_neon

#define RGB_RED  EXT_BGRX_RED
#define RGB_GREEN  EXT_BGRX_GREEN
#define RGB_BLUE  EXT_BGRX_BLUE
#define RGB_ALPHA  3
#define RGB_PIXELSIZE  EXT_BGRX_PIXELSIZE
#define jsimd_ycc_rgb_convert_neon  jsimd_ycc_extbgrx_convert_neon
#include "jdcolext-neon.c"
#undef RGB_RED
#undef RGB_GREEN
#undef RGB_BLUE
#undef RGB_ALPHA
#undef RGB_PIXELSIZE
#undef jsimd_ycc_rgb_convert_neon

#define RGB_RED  EXT_XBGR_RED
#define RGB_GREEN  EXT_XBGR_GREEN
#define RGB_BLUE  EXT_XBGR_BLUE
#define RGB_ALPHA  0
#define RGB_PIXELSIZE  EXT_XBGR_PIXELSIZE
#define jsimd_ycc_rgb_convert_neon  jsimd_ycc_extxbgr_convert_neon
#include "jdcolext-neon.c"
#undef RGB_RED
#undef RGB_GREEN
#undef RGB_BLUE
#undef RGB_ALPHA
#undef RGB_PIXELSIZE
#undef jsimd_ycc_rgb_convert_neon

#define RGB_RED  EXT_XRGB_RED
#define RGB_GREEN  EXT_XRGB_GREEN
#define RGB_BLUE  EXT_XRGB_BLUE
#define RGB_ALPHA  0
#define RGB_PIXELSIZE  EXT_XRGB_PIXELSIZE
#define jsimd_ycc_rgb_convert_neon  jsimd_ycc_extxrgb_convert_neon
#include "jdcolext-neon.c"
#undef RGB_RED
#undef RGB_GREEN
#undef RGB_BLUE
#undef RGB_ALPHA
#undef RGB_PIXELSIZE
#undef jsimd_ycc_rgb_convert_neon

#endif

#define RGB_RED  EXT_BGR_RED
#define RGB_GREEN  EXT_BGR_GREEN
#define RGB_BLUE  EXT_BGR_BLUE
#define RGB_PIXELSIZE  EXT_BGR_PIXELSIZE
#define jsimd_ycc_rgb_convert_neon  jsimd_ycc_extbgr_convert_neon
#include "jdcolext-neon.c"
#undef RGB_RED
#undef RGB_GREEN
#undef RGB_BLUE
#undef RGB_PIXELSIZE
#undef jsimd_ycc_rgb_convert_neon

/* YCbCr -> RGB565 Conversion */

#define RGB_PIXELSIZE  2
#define jsimd_ycc_rgb_convert_neon  jsimd_ycc_rgb565_convert_neon
#include "jdcolext-neon.c"
#undef RGB_PIXELSIZE
#undef jsimd_ycc_rgb_convert_neon
