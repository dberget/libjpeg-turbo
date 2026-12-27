# Arm64 benchmarks

We compared [0594a665](https://github.com/dberget/libjpeg-turbo/commit/0594a665)
against [upstream a09e1684](https://github.com/libjpeg-turbo/libjpeg-turbo/commit/a09e1684e478f24a7d37b2413e4e4367b0157541).
Of the 26 NEON functions left unchanged in the [previous round](../../ARM-BENCHMARKS.md),
17 gained at least 1% in both direct runs. Two others gained on the mixed
coefficient test. The other seven retain their original implementations.

## Direct measurements

The two columns give upstream cycles divided by fork cycles, first with
upstream loaded first and then with the fork loaded first. Both runs used
Apple Clang 21 on an M3 Pro and CMake Release static archives. We warmed up
four times and kept the best performance-core cycles per call for each
library from 101 alternating pairs, discarding pairs with efficiency-core
activity. The second run also reversed the initial timing order. Row calls
used 1,920 pixels and batches of 16. The block tests repeatedly processed
one synthetic block in batches of 512. The FDCT timing includes copying
the block. Huffman codes and quantization tables are synthetic fixtures.
These results measure individual routines, not complete image throughput.

Raw cycles and sample counts are in [first.csv](first.csv) and
[reverse.csv](reverse.csv). Names omit the jsimd_ prefix and _neon suffix.

| Routine | First | Reverse |
|---|---:|---:|
| `convsamp` | 1.007× | 1.001× |
| `encode_mcu_AC_first_prepare` | 1.459× | 1.457× |
| `encode_mcu_AC_refine_prepare` | 1.254× | 1.254× |
| `extbgr_gray_convert` | 1.399× | 1.407× |
| `extbgr_ycc_convert` | 2.416× | 2.419× |
| `extbgrx_gray_convert` | 1.327× | 1.323× |
| `extbgrx_ycc_convert` | 2.220× | 2.220× |
| `extrgb_gray_convert` | 1.409× | 1.408× |
| `extrgb_ycc_convert` | 2.419× | 2.421× |
| `extrgbx_gray_convert` | 1.633× | 1.630× |
| `extrgbx_ycc_convert` | 2.227× | 2.228× |
| `extxbgr_gray_convert` | 1.323× | 1.323× |
| `extxbgr_ycc_convert` | 2.219× | 2.222× |
| `extxrgb_gray_convert` | 1.318× | 1.323× |
| `extxrgb_ycc_convert` | 2.222× | 2.221× |
| `fdct_ifast` | 0.999× | 1.000× |
| `fdct_islow` | 0.998× | 1.000× |
| `h1v2_fancy_upsample` | 2.382× | 2.378× |
| `h2v1_downsample` | 1.057× | 1.063× |
| `h2v1_extbgr_merged_upsample` | 1.000× | 1.000× |
| `h2v1_extbgrx_merged_upsample` | 1.078× | 1.079× |
| `h2v1_extrgb_merged_upsample` | 0.999× | 1.001× |
| `h2v1_extrgbx_merged_upsample` | 1.079× | 1.079× |
| `h2v1_extxbgr_merged_upsample` | 1.078× | 1.083× |
| `h2v1_extxrgb_merged_upsample` | 1.079× | 1.083× |
| `h2v1_fancy_upsample` | 1.511× | 1.512× |
| `h2v1_merged_upsample` | 1.003× | 0.999× |
| `h2v1_upsample` | 1.445× | 1.464× |
| `h2v2_downsample` | 1.026× | 1.026× |
| `h2v2_extbgr_merged_upsample` | 1.080× | 1.078× |
| `h2v2_extbgrx_merged_upsample` | 1.226× | 1.225× |
| `h2v2_extrgb_merged_upsample` | 1.077× | 1.079× |
| `h2v2_extrgbx_merged_upsample` | 1.210× | 1.210× |
| `h2v2_extxbgr_merged_upsample` | 1.206× | 1.207× |
| `h2v2_extxrgb_merged_upsample` | 1.207× | 1.206× |
| `h2v2_fancy_upsample` | 1.117× | 1.117× |
| `h2v2_merged_upsample` | 1.078× | 1.078× |
| `h2v2_upsample` | 1.201× | 1.206× |
| `huff_encode_one_block` | 1.002× | 0.998× |
| `idct_2x2` | 1.071× | 1.071× |
| `idct_4x4` | 1.000× | 1.000× |
| `idct_ifast` | 0.999× | 1.000× |
| `idct_islow` | 1.025× | 1.026× |
| `quantize` | 1.087× | 1.088× |
| `rgb_gray_convert` | 1.403× | 1.395× |
| `rgb_ycc_convert` | 2.418× | 2.420× |
| `ycc_extbgr_convert` | 1.017× | 1.021× |
| `ycc_extbgrx_convert` | 1.152× | 1.154× |
| `ycc_extrgb_convert` | 1.020× | 1.017× |
| `ycc_extrgbx_convert` | 1.153× | 1.150× |
| `ycc_extxbgr_convert` | 1.151× | 1.149× |
| `ycc_extxrgb_convert` | 1.151× | 1.150× |
| `ycc_rgb565_convert` | 1.043× | 1.046× |
| `ycc_rgb_convert` | 1.019× | 1.018× |

## Mixed and constant blocks

We read all 851 blocks of testorig.jpg in component order. 39 had no AC
coefficients. We then repeated the test with all AC coefficients cleared.
Each timed batch processes the entire sequence. We use the image's raw
quantization values for all IDCT routines. The fast IDCT normally takes
scaled multipliers, so its timing is illustrative. The Huffman test uses
fixed nine-bit codes and resets the bit buffer per block. See the
[first](blocks-first.csv) and [reverse](blocks-reverse.csv) runs.

| Routine | Original blocks | DC only |
|---|---:|---:|
| Accurate IDCT | 1.056× / 1.061× | 2.211× / 2.252× |
| Fast IDCT | 1.042× / 1.024× | 2.336× / 2.360× |
| 4×4 IDCT | 1.018× / 1.026× | 1.309× / 1.307× |
| First AC scan, coefficients 6–63 | 1.437× / 1.440× | — |
| Refinement, coefficients 6–63 | 1.207× / 1.206× | — |

## What worked

* The [Ouro](ouro/) experiments tested four permutation strategies against
  scalar indexing for AC order, full zigzag and matrix transpose. The main
  costs per eight outputs were up to two four-register lookups and an OR
  for split tables, smaller row groups for grouped tables, two byte-plane
  lookups and two ZIPs per sixteen outputs, or up to eight single-register
  lookups plus ORs. The byte-plane version fits progressive AC preparation.
  Its Ouro permutation puts DC last for comparison. The library uses an
  out-of-range index to zero unused lanes for the 63- and 58-value scans.
  For other bands the existing gather remains. Table transposes slowed
  forward DCT and fast IDCT by about 5–8%.
* Merged upsampling duplicates chroma differences, reusing them across two
  rows for h2v2. Paired tables pack four-byte layouts. Three-byte h2v2
  favors interleaved stores. Three-byte h2v1 lost with both approaches.
  Permuting each channel separately, changing the green arithmetic,
  shifting to pack even/odd bytes, and unrolling failed to improve it.
* Quantization selects odd halfwords of widened products with UZP2.
  Ouro's instruction search found no shorter sign restoration in its
  tested set. RGB565 keeps green scaled until the final insertion.
* The 2×2 IDCT pairs columns before storing. The other inverse transforms
  reuse existing sparsity tests to fill constant blocks. An unconditional
  scan cost 4–15% on dense blocks. We also discarded an early Huffman exit
  that doubled DC-only throughput but lost about 4% on the photo, a sparse
  scalar lookup that tied, and an XOR-based sample conversion that lost 2%.

## Reproduction on Apple Silicon

Build upstream and the fork in separate directories with CMake Release,
ENABLE_SHARED=OFF and WITH_TURBOJPEG=OFF. From this directory run

    set -- "$upstream_src" "$upstream_build" "$fork_src" "$fork_build"
    sh stress.sh "$@"
    sh sweep.sh "$@"
    REVERSE_ORDER=1 sh sweep.sh "$@"
    sh corpus.sh "$@"
    REVERSE_ORDER=1 sh corpus.sh "$@"

The stress test checks 131,072 coefficient cases, including all signed
16-bit DC values with unit multipliers, varied scan lengths and point
transforms, and all 16,777,216 YCbCr inputs for RGB565. The sweep checks
all routines and compares logical row tails through width 260. Both
Release CTest configurations passed, 212/212 without TurboJPEG and
332/332 with it.

### Ouro and the C backend

Use a checkout with the C backend in Ouro commit 515c5387 or later.
In a writable copy of the ouro directory, with an absolute path to the
Ouro executable in O, run

    d=$(mktemp -d)
    python3 generate.py "$d"
    python3 color.py
    for s in run color quant extras probe; do sh "$s.sh" "$O" "$d"; done

The scripts compile generated C with clang and check bytes against Ouro.
Look for the comparison in each log. The library adapts the useful parts
to its row pointers, strides, dispatch and tail handling. The standalone
programs model inner loops on whole groups. In particular, merged.ouro
uses 32 input bytes per group and writes 64 bytes to an output of twice
the input length. Ouro could not prove the bounds of its four stores
automatically. The fast export passed the supplied guarded tests.

Ouro's challenge runs found no mismatch in 30,954 AC permutation inputs
or 16,477 quantization inputs. Standalone timings were noisy and did not
consistently predict the library result. The direct comparisons above
use the integrated C implementations.
