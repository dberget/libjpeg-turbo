# Arm NEON results

The [pipeline build](https://github.com/dberget/libjpeg-turbo/commit/195f587b)
includes the earlier RGBX compression and decompression work. This branch
extends the fixed-point color calculations to more RGB and BGR layouts,
uses paired lookup tables to write packed triples, and changes seven
resampling routines. Nested rounded and truncating averages implement
the two phases of one-dimensional fancy upsampling. The two-dimensional
version reuses vertical sums across adjacent groups.

## Direct calls

We compared all 54 NEON entry points in the static archive against
[upstream a09e1684](https://github.com/libjpeg-turbo/libjpeg-turbo/commit/a09e1684e478f24a7d37b2413e4e4367b0157541)
on one Apple M3 Pro with Apple Clang 21.0.0, CMake Release, shared libraries
and TurboJPEG disabled. Each archive was linked into its own dynamically
loaded wrapper. The table omits the common jsimd_ prefix and _neon suffix.

For each function we timed alternating batches after four warmup pairs,
keeping 101 pairs with performance-core cycles and no efficiency-core
activity. Each ratio divides the best upstream cycles by the best fork
cycles. The second run reversed both library loading and starting order.
Larger ratios mean higher throughput. Row functions used 16 calls per
batch at 1,920 pixels, with the row count and chroma width appropriate
to each operation. Other functions used 512 calls on synthetic blocks.
Forward DCT includes copying the input. Huffman and quantization tests
use fixed synthetic tables. All timings include the wrapper call.

We compared outputs on four synthetic inputs at widths 256, 1,920 and
4,096 for row operations and on four block inputs for block operations.
Additional row checks compared logical output through width 260,
starting at 1 for most functions and 8 for fancy upsampling.

The 28 changed routines gained at least 1% in both runs. The other 26
provide a check on timing noise. In particular, two experiments with
merged upsampling failed to improve throughput consistently, so this
branch retains upstream's merged paths. These are hot-buffer results
on one CPU. Whole-image performance depends on which paths run and how
much time the rest of the codec takes.

| Function | Upstream cycles/call | Fork cycles/call | Speedup | Reverse speedup |
|---|---:|---:|---:|---:|
| `convsamp` | 8.95 | 8.97 | 0.998× | 1.005× |
| `encode_mcu_AC_first_prepare` | 47.90 | 47.84 | 1.001× | 1.000× |
| `encode_mcu_AC_refine_prepare` | 61.34 | 61.35 | 1.000× | 1.000× |
| `extbgr_gray_convert` | 828.38 | 589.81 | 1.405× | 1.405× |
| `extbgr_ycc_convert` | 2209.12 | 915.44 | 2.413× | 2.418× |
| `extbgrx_gray_convert` | 981.38 | 739.50 | 1.327× | 1.318× |
| `extbgrx_ycc_convert` | 2356.69 | 1060.94 | 2.221× | 2.222× |
| `extrgb_gray_convert` | 828.62 | 589.69 | 1.405× | 1.403× |
| `extrgb_ycc_convert` | 2211.81 | 914.31 | 2.419× | 2.422× |
| `extrgbx_gray_convert` | 978.56 | 600.69 | 1.629× | 1.629× |
| `extrgbx_ycc_convert` | 2355.44 | 1057.00 | 2.228× | 2.228× |
| `extxbgr_gray_convert` | 978.50 | 739.69 | 1.323× | 1.323× |
| `extxbgr_ycc_convert` | 2357.69 | 1062.00 | 2.220× | 2.221× |
| `extxrgb_gray_convert` | 978.62 | 740.44 | 1.322× | 1.323× |
| `extxrgb_ycc_convert` | 2356.31 | 1061.00 | 2.221× | 2.221× |
| `fdct_ifast` | 33.84 | 33.84 | 1.000× | 1.000× |
| `fdct_islow` | 53.44 | 53.46 | 1.000× | 1.001× |
| `h1v2_fancy_upsample` | 481.62 | 185.88 | 2.591× | 2.559× |
| `h2v1_downsample` | 165.25 | 141.06 | 1.171× | 1.170× |
| `h2v1_extbgr_merged_upsample` | 1000.19 | 1000.88 | 0.999× | 1.000× |
| `h2v1_extbgrx_merged_upsample` | 1156.50 | 1156.00 | 1.000× | 0.998× |
| `h2v1_extrgb_merged_upsample` | 999.94 | 1000.19 | 1.000× | 1.000× |
| `h2v1_extrgbx_merged_upsample` | 1156.44 | 1153.75 | 1.002× | 0.999× |
| `h2v1_extxbgr_merged_upsample` | 1156.44 | 1156.69 | 1.000× | 0.997× |
| `h2v1_extxrgb_merged_upsample` | 1158.88 | 1158.06 | 1.001× | 0.999× |
| `h2v1_fancy_upsample` | 300.56 | 159.94 | 1.879× | 1.881× |
| `h2v1_merged_upsample` | 999.25 | 999.19 | 1.000× | 1.000× |
| `h2v1_upsample` | 149.31 | 103.19 | 1.447× | 1.456× |
| `h2v2_downsample` | 179.38 | 175.00 | 1.025× | 1.027× |
| `h2v2_extbgr_merged_upsample` | 1619.00 | 1619.12 | 1.000× | 1.000× |
| `h2v2_extbgrx_merged_upsample` | 1931.00 | 1920.75 | 1.005× | 1.006× |
| `h2v2_extrgb_merged_upsample` | 1618.44 | 1618.81 | 1.000× | 1.000× |
| `h2v2_extrgbx_merged_upsample` | 1920.00 | 1932.50 | 0.994× | 0.994× |
| `h2v2_extxbgr_merged_upsample` | 1915.94 | 1927.12 | 0.994× | 0.994× |
| `h2v2_extxrgb_merged_upsample` | 1913.44 | 1926.94 | 0.993× | 0.994× |
| `h2v2_fancy_upsample` | 637.69 | 567.31 | 1.124× | 1.122× |
| `h2v2_merged_upsample` | 1618.25 | 1619.12 | 1.000× | 1.000× |
| `h2v2_upsample` | 210.25 | 175.00 | 1.201× | 1.200× |
| `huff_encode_one_block` | 315.77 | 316.33 | 0.998× | 1.001× |
| `idct_2x2` | 14.86 | 14.84 | 1.001× | 1.002× |
| `idct_4x4` | 30.86 | 30.86 | 1.000× | 1.000× |
| `idct_ifast` | 42.48 | 42.53 | 0.999× | 0.999× |
| `idct_islow` | 77.49 | 77.55 | 0.999× | 1.000× |
| `quantize` | 24.84 | 24.83 | 1.000× | 1.000× |
| `rgb_gray_convert` | 828.12 | 591.25 | 1.401× | 1.398× |
| `rgb_ycc_convert` | 2210.56 | 913.25 | 2.421× | 2.421× |
| `ycc_extbgr_convert` | 1213.94 | 1191.06 | 1.019× | 1.019× |
| `ycc_extbgrx_convert` | 1371.81 | 1191.38 | 1.151× | 1.153× |
| `ycc_extrgb_convert` | 1212.75 | 1192.50 | 1.017× | 1.020× |
| `ycc_extrgbx_convert` | 1372.06 | 1189.50 | 1.153× | 1.147× |
| `ycc_extxbgr_convert` | 1368.62 | 1192.69 | 1.147× | 1.151× |
| `ycc_extxrgb_convert` | 1368.00 | 1191.94 | 1.148× | 1.150× |
| `ycc_rgb565_convert` | 1239.12 | 1239.38 | 1.000× | 1.001× |
| `ycc_rgb_convert` | 1215.12 | 1193.44 | 1.018× | 1.018× |

## Validation

Both static Release configurations passed CTest on this machine, with
212/212 tests without TurboJPEG and 332/332 with TurboJPEG enabled.
The four-byte converter also matched scalar RGBX and upstream across
all 16,777,216 YCbCr triples and passed 8,193 guard-page width checks.

## Complete RGBX decoding

One additional run with the pipeline build and upstream loaded first
showed a median throughput change of +0.84% across 12 cases. All outputs
matched. The 10th to 90th percentile range crossed parity in every case.
These small differences should be treated as tentative.

| Input | 4:2:0 Q75 | 4:2:0 Q95 | 4:4:4 Q75 | 4:4:4 Q95 |
|---|---:|---:|---:|---:|
| testorig 227×149 | +1.44% | +1.44% | +0.55% | +0.56% |
| Tiled testorig 1080p | +1.57% | +1.73% | +0.54% | +1.12% |
| Synthetic 1080p | +1.32% | +0.51% | +0.55% | −0.17% |

Both libraries decoded the same JPEG in memory with default fancy
upsampling. Each measurement includes decoder setup and destruction.
Each cell shows the median paired change in throughput, alternating
execution order after four warmups. The small input used eight decodes
per timing. The others used one. We kept 51 performance-core pairs per
case except tiled Q95 4:2:0 (9) and tiled Q75 4:4:4 (21). The run resumed
at the latter case after only two eligible pairs in the first attempt.
