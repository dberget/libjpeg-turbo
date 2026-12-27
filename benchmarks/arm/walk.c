#include "simd/jsimdint.h"
typedef void convert(JSAMPARRAY, JDIMENSION, DCTELEM *);
convert *get_converter(void)
{
    return jsimd_convsamp_neon;
}
