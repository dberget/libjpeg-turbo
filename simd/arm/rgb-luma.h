/* Fork-specific fixed-point luma calculation adapted from Ouro. */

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
