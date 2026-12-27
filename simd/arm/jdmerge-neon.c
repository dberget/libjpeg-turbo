/*
 * Merged Upsampling/Color Conversion (Arm Neon)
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
/* Fork: expand each chroma difference once, then reuse it across the
 * two adjacent luma samples and, for h2v2, across both output rows.
 */
typedef struct {
  int16x8_t r, g, b;
} merged_delta;

static INLINE merged_delta
merged_low(int16x8_t r, int16x8_t g, int16x8_t b)
{
  merged_delta d = { vzip1q_s16(r, r), vzip1q_s16(g, g), vzip1q_s16(b, b) };

  return d;
}

static INLINE merged_delta
merged_high(int16x8_t r, int16x8_t g, int16x8_t b)
{
  merged_delta d = { vzip2q_s16(r, r), vzip2q_s16(g, g), vzip2q_s16(b, b) };

  return d;
}

static INLINE int16x8_t
merged_sum(int16x8_t delta, uint8x8_t y)
{
  return vreinterpretq_s16_u16(vaddw_u8(vreinterpretq_u16_s16(delta), y));
}

/* Fork: for h2v1 keep luma separated into odd and even samples. */
static INLINE uint8x16_t
merged_alternate(int16x8_t delta, uint8x8_t even, uint8x8_t odd)
{
  uint8x8_t a = vqmovun_s16(merged_sum(delta, even));
  uint8x8_t b = vqmovun_s16(merged_sum(delta, odd));

  return vzip1q_u8(vcombine_u8(a, a), vcombine_u8(b, b));
}

/* For centered b and r, 64 * (G - Y) before rounding equals
 * 84*r - 20048*(36*b + 212*r)/32768.  The inner floor drops only
 * fractional bits that the final rounded shift discards anyway.
 * The largest absolute intermediate is 31744.
 */
static INLINE uint8x16x3_t
merged_triples(uint8x8_t even, uint8x8_t odd, uint8x8_t cb, uint8x8_t cr)
{
  uint16x8_t bias = vdupq_n_u16((uint16_t)-128);
  int16x8_t b = vreinterpretq_s16_u16(vaddw_u8(bias, cb));
  int16x8_t r = vreinterpretq_s16_u16(vaddw_u8(bias, cr));
  int16x8_t t = vmlaq_n_s16(vmulq_n_s16(b, 36), r, 212);
  int16x8_t h = vmlaq_n_s16(vqdmulhq_n_s16(t, -20048), r, 84);
  int16x8_t dg = vrshrq_n_s16(h, 6);
  int16x8_t dr = vqrdmulhq_n_s16(vshlq_n_s16(r, 1), F_1_402);
  int16x8_t db = vqrdmulhq_n_s16(vshlq_n_s16(b, 1), F_1_772);
  uint8x16x3_t rgb;

  rgb.val[0] = merged_alternate(dr, even, odd);
  rgb.val[1] = merged_alternate(dg, even, odd);
  rgb.val[2] = merged_alternate(db, even, odd);
  return rgb;
}

static INLINE uint8x16_t
merged_channel(int16x8_t lo, int16x8_t hi, uint8x16_t y)
{
  return vqmovun_high_s16(vqmovun_s16(merged_sum(lo, vget_low_u8(y))),
                          merged_sum(hi, vget_high_u8(y)));
}

/* Ouro's paired tables store R and B together, then opacity and G. */
static INLINE void
merged_store8(JSAMPROW dst, uint8x8_t y, merged_delta d, uint8x16_t index)
{
  uint8x16x2_t pair;

  pair.val[0] = vqmovun_high_s16(vqmovun_s16(merged_sum(d.r, y)),
                                 merged_sum(d.b, y));
  pair.val[1] = vqmovun_high_s16(vdup_n_u8(255), merged_sum(d.g, y));
  vst1q_u8(dst, vqtbl2q_u8(pair, index));
  vst1q_u8(dst + 16, vqtbl2q_u8(pair, vaddq_u8(index, vdupq_n_u8(4))));
}
#endif


/* Include inline routines for colorspace extensions. */

#include "jdmrgext-neon.c"
#undef RGB_RED
#undef RGB_GREEN
#undef RGB_BLUE
#undef RGB_PIXELSIZE

#define RGB_RED  EXT_RGB_RED
#define RGB_GREEN  EXT_RGB_GREEN
#define RGB_BLUE  EXT_RGB_BLUE
#define RGB_PIXELSIZE  EXT_RGB_PIXELSIZE
#define jsimd_h2v1_merged_upsample_neon  jsimd_h2v1_extrgb_merged_upsample_neon
#define jsimd_h2v2_merged_upsample_neon  jsimd_h2v2_extrgb_merged_upsample_neon
#include "jdmrgext-neon.c"
#undef RGB_RED
#undef RGB_GREEN
#undef RGB_BLUE
#undef RGB_PIXELSIZE
#undef jsimd_h2v1_merged_upsample_neon
#undef jsimd_h2v2_merged_upsample_neon

#define RGB_RED  EXT_RGBX_RED
#define RGB_GREEN  EXT_RGBX_GREEN
#define RGB_BLUE  EXT_RGBX_BLUE
#define RGB_ALPHA  3
#define RGB_PIXELSIZE  EXT_RGBX_PIXELSIZE
#define jsimd_h2v1_merged_upsample_neon  jsimd_h2v1_extrgbx_merged_upsample_neon
#define jsimd_h2v2_merged_upsample_neon  jsimd_h2v2_extrgbx_merged_upsample_neon
#include "jdmrgext-neon.c"
#undef RGB_RED
#undef RGB_GREEN
#undef RGB_BLUE
#undef RGB_ALPHA
#undef RGB_PIXELSIZE
#undef jsimd_h2v1_merged_upsample_neon
#undef jsimd_h2v2_merged_upsample_neon

#define RGB_RED  EXT_BGR_RED
#define RGB_GREEN  EXT_BGR_GREEN
#define RGB_BLUE  EXT_BGR_BLUE
#define RGB_PIXELSIZE  EXT_BGR_PIXELSIZE
#define jsimd_h2v1_merged_upsample_neon  jsimd_h2v1_extbgr_merged_upsample_neon
#define jsimd_h2v2_merged_upsample_neon  jsimd_h2v2_extbgr_merged_upsample_neon
#include "jdmrgext-neon.c"
#undef RGB_RED
#undef RGB_GREEN
#undef RGB_BLUE
#undef RGB_PIXELSIZE
#undef jsimd_h2v1_merged_upsample_neon
#undef jsimd_h2v2_merged_upsample_neon

#define RGB_RED  EXT_BGRX_RED
#define RGB_GREEN  EXT_BGRX_GREEN
#define RGB_BLUE  EXT_BGRX_BLUE
#define RGB_ALPHA  3
#define RGB_PIXELSIZE  EXT_BGRX_PIXELSIZE
#define jsimd_h2v1_merged_upsample_neon  jsimd_h2v1_extbgrx_merged_upsample_neon
#define jsimd_h2v2_merged_upsample_neon  jsimd_h2v2_extbgrx_merged_upsample_neon
#include "jdmrgext-neon.c"
#undef RGB_RED
#undef RGB_GREEN
#undef RGB_BLUE
#undef RGB_ALPHA
#undef RGB_PIXELSIZE
#undef jsimd_h2v1_merged_upsample_neon
#undef jsimd_h2v2_merged_upsample_neon

#define RGB_RED  EXT_XBGR_RED
#define RGB_GREEN  EXT_XBGR_GREEN
#define RGB_BLUE  EXT_XBGR_BLUE
#define RGB_ALPHA  0
#define RGB_PIXELSIZE  EXT_XBGR_PIXELSIZE
#define jsimd_h2v1_merged_upsample_neon  jsimd_h2v1_extxbgr_merged_upsample_neon
#define jsimd_h2v2_merged_upsample_neon  jsimd_h2v2_extxbgr_merged_upsample_neon
#include "jdmrgext-neon.c"
#undef RGB_RED
#undef RGB_GREEN
#undef RGB_BLUE
#undef RGB_ALPHA
#undef RGB_PIXELSIZE
#undef jsimd_h2v1_merged_upsample_neon
#undef jsimd_h2v2_merged_upsample_neon

#define RGB_RED  EXT_XRGB_RED
#define RGB_GREEN  EXT_XRGB_GREEN
#define RGB_BLUE  EXT_XRGB_BLUE
#define RGB_ALPHA  0
#define RGB_PIXELSIZE  EXT_XRGB_PIXELSIZE
#define jsimd_h2v1_merged_upsample_neon  jsimd_h2v1_extxrgb_merged_upsample_neon
#define jsimd_h2v2_merged_upsample_neon  jsimd_h2v2_extxrgb_merged_upsample_neon
#include "jdmrgext-neon.c"
#undef RGB_RED
#undef RGB_GREEN
#undef RGB_BLUE
#undef RGB_ALPHA
#undef RGB_PIXELSIZE
#undef jsimd_h2v1_merged_upsample_neon
