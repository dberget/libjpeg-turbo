# Arm64 benchmarks

## Standalone sample conversion and fast forward DCT

We measured [8898f2ba](https://github.com/dberget/libjpeg-turbo/commit/8898f2ba)
against [upstream a09e1684](https://github.com/libjpeg-turbo/libjpeg-turbo/commit/a09e1684e478f24a7d37b2413e4e4367b0157541)
on an Apple M3 Pro with Apple Clang 21, Release static builds and the
same two load orders as the earlier sweep. These numbers compare compiled
library implementations. Ouro's native and exported C timings are separate.

**51 of 54** cleared 1% in both runs of the common sweep. The two inverse
DCTs below cleared 1% on the mixed block sequence. Sample conversion only
cleared it in the isolated repeated-block test. All 54 therefore have a
measured win on at least one workload. The benefit varies with the caller
and the input.

| Routine and input | First | Reverse |
|---|---:|---:|
| Fast FDCT, including block copy | 1.0304× | 1.0304× |
| Sample conversion, sweep wrapper | 1.0059× | 1.0064× |
| Sample conversion, direct, same block | 1.0271× | 1.0282× |
| Sample conversion, direct, consecutive blocks | 0.9955× | 0.9989× |
| Fast IDCT, mixed blocks | 1.0177× | 1.0170× |
| 4×4 IDCT, mixed blocks | 1.0247× | 1.0145× |
| Fused conversion + fast FDCT, separate comparison | 1.1477× | 1.1400× |

The [sweep](sweep-first.csv) and [reverse sweep](sweep-reverse.csv)
use the best cycles in 101 pairs as described below. See also the mixed
[block runs](corpus-first.csv) and [reverse order](corpus-reverse.csv).
For fast inverse DCT we moved the dense case ahead of the sparse cases
after the previous mixed-block advantage disappeared in an intermediate
build. Code layout can affect small differences.

The [direct converter test](walk-first.csv) and [reverse run](walk-reverse.csv)
call the internal function pointers with the same rows and destination.
Each batch repeats offset zero or advances eight pixels at a time across
1,920 pixels. The table uses the median of 501 performance-core pairs.
The CSVs also report the ratio of best cycle counts. A control with two
copies of upstream exposed a 3% bias when using different output addresses.
Both timed calls now reuse one address. We check all 240 outputs separately.

The converter stages the eight pointers before loading samples. We tried
80 schedules in C, widening subtraction, sign extension after XOR, grouped
stores and hand-scheduled assembly. The selected order leaves raster stores
intact. The small repeated-block gain did not carry over to consecutive blocks.

For fast FDCT, the converter guarantees values from −128 to 127. Gather the
low bytes, pack adjacent columns into low and high halves, and gather their
mirror columns in matching order. Signed widening sums and differences
then use both halves without extracting lanes. Pairing each column with
its own mirror in one register tied upstream. Deinterleaving byte loads
lost time. Changing the later transpose alone had little effect.

The [Ouro model](ouro/center.ouro) covers this first stage. The reference
explicitly sign-extends each low byte so arbitrary challenge inputs test
the model's narrowing semantics. The challenge passed 36,916 inputs and
the C export matched on four files. The integrated stress test separately
compares centered samples, standalone and fused fast DCT, and accurate DCT
against upstream on 131,072 cases. All 198 image cases matched. CTest
passed 212/212 static tests without TurboJPEG, 332/332 static tests with
TurboJPEG and 332/332 shared tests with TurboJPEG.

Full compression gained 13–19% on testorig and 12–23% on noise over
upstream, including previous changes. See [first](encode-first.csv) and
[reverse](encode-reverse.csv). Normal fast compression already uses the
fused path. The standalone FDCT gain does not compound with fusion.

Use the reproduction commands below, adding these from the benchmark directory
with the same four arguments.

    sh walk.sh "$@"
    REVERSE_ORDER=1 sh walk.sh "$@"

In the writable Ouro copy after generate.py, also run

    sh center.sh "$O" "$d"

## Previous measurements at c8258470

We compared [c8258470](https://github.com/dberget/libjpeg-turbo/commit/c8258470)
against [upstream a09e1684](https://github.com/libjpeg-turbo/libjpeg-turbo/commit/a09e1684e478f24a7d37b2413e4e4367b0157541).
The original 54 are the Arm NEON entry points in this sweep. We count
a win at 1% or better in both load orders. **50** passed on the direct
fixture. **Two more** (fast and 4×4 inverse DCT) passed on the mixed
block sequence below. Sample conversion and fast forward DCT were close
to parity separately. The extra row `convsamp_ifast` compares their
fused implementation against both calls in sequence and counts separately.

## Full JPEG compression

We compressed RGB to 4:2:0 in memory, including setup and teardown.
The table shows median baseline cycles divided by fork cycles for 51
performance-core pairs after four warmups. Each cell lists both load orders.
Every pair produced identical JPEG bytes. The two inputs are a 227×149
photo and 512×512 pseudo-random RGB noise. Results depend on image content
and code layout. The upstream comparison includes earlier fork changes.

| Input | DCT | Quality | vs. bcc29640 | vs. upstream |
|---|---|---:|---:|---:|
| testorig | accurate | 75 | 1.0163× / 1.0200× | 1.1810× / 1.1396× |
| testorig | accurate | 95 | 1.0183× / 1.0303× | 1.1819× / 1.1396× |
| noise | accurate | 75 | 1.0492× / 1.0359× | 1.1167× / 1.1213× |
| noise | accurate | 95 | 1.1387× / 1.1455× | 1.2135× / 1.1937× |
| testorig | fast | 75 | 1.0368× / 1.0378× | 1.2259× / 1.1788× |
| testorig | fast | 95 | 1.0387× / 1.0434× | 1.2258× / 1.1767× |
| noise | fast | 75 | 1.0523× / 1.0474× | 1.1306× / 1.1328× |
| noise | fast | 95 | 1.1481× / 1.1340× | 1.2171× / 1.2161× |

The CSVs include the 10th and 90th percentiles for the previous fork
([first](prev-first.csv), [reverse](prev-reverse.csv)) and upstream
([first](upstream-first.csv), [reverse](upstream-reverse.csv)).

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
| `convsamp` | 1.0039× | 1.0090× |
| `convsamp_ifast` | 1.1484× | 1.1500× |
| `encode_mcu_AC_first_prepare` | 1.4269× | 1.4274× |
| `encode_mcu_AC_refine_prepare` | 1.2546× | 1.2541× |
| `extbgr_gray_convert` | 1.4053× | 1.4063× |
| `extbgr_ycc_convert` | 2.4177× | 2.4176× |
| `extbgrx_gray_convert` | 1.3274× | 1.3229× |
| `extbgrx_ycc_convert` | 2.2204× | 2.2216× |
| `extrgb_gray_convert` | 1.4006× | 1.4048× |
| `extrgb_ycc_convert` | 2.4183× | 2.4206× |
| `extrgbx_gray_convert` | 1.6285× | 1.6286× |
| `extrgbx_ycc_convert` | 2.2270× | 2.2293× |
| `extxbgr_gray_convert` | 1.3233× | 1.3235× |
| `extxbgr_ycc_convert` | 2.2184× | 2.2214× |
| `extxrgb_gray_convert` | 1.3216× | 1.3249× |
| `extxrgb_ycc_convert` | 2.2214× | 2.2225× |
| `fdct_ifast` | 1.0006× | 1.0003× |
| `fdct_islow` | 1.0410× | 1.0375× |
| `h1v2_fancy_upsample` | 2.4552× | 2.4441× |
| `h2v1_downsample` | 1.2322× | 1.2385× |
| `h2v1_extbgr_merged_upsample` | 1.0389× | 1.0438× |
| `h2v1_extbgrx_merged_upsample` | 1.0791× | 1.0793× |
| `h2v1_extrgb_merged_upsample` | 1.0385× | 1.0410× |
| `h2v1_extrgbx_merged_upsample` | 1.0783× | 1.0768× |
| `h2v1_extxbgr_merged_upsample` | 1.0739× | 1.0763× |
| `h2v1_extxrgb_merged_upsample` | 1.0759× | 1.0776× |
| `h2v1_fancy_upsample` | 1.8774× | 1.8697× |
| `h2v1_merged_upsample` | 1.0394× | 1.0430× |
| `h2v1_upsample` | 1.4492× | 1.4535× |
| `h2v2_downsample` | 1.0514× | 1.0257× |
| `h2v2_extbgr_merged_upsample` | 1.0774× | 1.0785× |
| `h2v2_extbgrx_merged_upsample` | 1.2191× | 1.2180× |
| `h2v2_extrgb_merged_upsample` | 1.0770× | 1.0768× |
| `h2v2_extrgbx_merged_upsample` | 1.2162× | 1.2166× |
| `h2v2_extxbgr_merged_upsample` | 1.2068× | 1.2070× |
| `h2v2_extxrgb_merged_upsample` | 1.2219× | 1.2232× |
| `h2v2_fancy_upsample` | 1.1172× | 1.1204× |
| `h2v2_merged_upsample` | 1.0776× | 1.0783× |
| `h2v2_upsample` | 1.2066× | 1.2061× |
| `huff_encode_one_block` | 1.6954× | 1.7051× |
| `idct_2x2` | 1.0740× | 1.0715× |
| `idct_4x4` | 1.0000× | 1.0003× |
| `idct_ifast` | 0.9978× | 0.9965× |
| `idct_islow` | 1.0309× | 1.0293× |
| `quantize` | 1.0875× | 1.0876× |
| `rgb_gray_convert` | 1.4043× | 1.4018× |
| `rgb_ycc_convert` | 2.4176× | 2.4213× |
| `ycc_extbgr_convert` | 1.0191× | 1.0190× |
| `ycc_extbgrx_convert` | 1.1506× | 1.1543× |
| `ycc_extrgb_convert` | 1.0186× | 1.0195× |
| `ycc_extrgbx_convert` | 1.1512× | 1.1512× |
| `ycc_extxbgr_convert` | 1.1474× | 1.1504× |
| `ycc_extxrgb_convert` | 1.1493× | 1.1510× |
| `ycc_rgb565_convert` | 1.0466× | 1.0456× |
| `ycc_rgb_convert` | 1.0193× | 1.0189× |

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
| Huffman | 1.0365× / 1.0392× | 1.0000× / 1.0000× |
| Accurate IDCT | 1.0448× / 1.0546× | 2.2098× / 2.2453× |
| 4×4 IDCT | 1.0299× / 1.0181× | 1.3097× / 1.3063× |
| Fast IDCT | 1.0316× / 1.0244× | 2.3233× / 2.3700× |
| First AC scan, coefficients 6–63 | 1.4396× / 1.4393× | — |
| Refinement, coefficients 6–63 | 1.2076× / 1.2065× | — |

## The last seven

* Huffman encoding combines adjacent leading nonzero AC symbols into a
  single bit-buffer update. The dense synthetic case benefits most.
  The mixed sequence gains 3.7–3.9% and constant blocks tie. Clearing the
  lowest bit and pairing symbols across gaps failed to give consistent
  gains. The final pair writer is hand-written C. The stress test caught
  a buffer-state difference when only the second symbol caused a flush.
  The corrected code preserves the unused bits too.
* Accurate FDCT distributes the shared odd rotation. Ouro's solver
  recovered −6436 and 6437, preserving the asymmetry of the original
  rounded constants. The solution passed 44 of 44 exam cases.
* Three merged 4:2:2 RGB/BGR routines now handle 32 pixels at a time.
  The green-channel models agree across all 65,536 chroma pairs.
  The 4:2:2 downsampler also improved after switching to four-way
  loads, alternating rounded and truncated averages, and ZIP.
* For fast FDCT, a table lookup gathers opposite columns directly
  from sample bytes. The level shift cancels in differences and moves
  to the DC term in the first pass. This avoids a separate block
  conversion when both 8-bit NEON methods are active and profiling is
  off. Grouped stores, paired loads, alternative transposes and doubled
  multipliers gave no convincing standalone win.

## Earlier experiments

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
  favors interleaved stores. In that round, three-byte h2v1 lost with both approaches.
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

    sh encode.sh "$@"
    REVERSE_ORDER=1 sh encode.sh "$@"
    python3 images.py "$upstream_build" "$fork_build"

For the incremental comparison, replace the first two arguments of
encode.sh with the source and build directories for bcc29640.

The stress test checks 131,072 coefficient cases, including all signed
16-bit DC values with unit multipliers, varied scan lengths and point
transforms, randomized Huffman lengths and initial bit counts, sample
offsets, fused and accurate forward DCT results, and all 16,777,216 YCbCr inputs for RGB565. The sweep checks
all routines and compares logical row tails through width 260. Both
Release CTest configurations passed, 212/212 without TurboJPEG and
332/332 with it. In 198 additional image cases the JPEG bytes and
decoded RGB pixels matched upstream. The shared libraries also built
with the same exported function names as upstream.

### Ouro and the C backend

Use a checkout with the C backend in Ouro commit 515c5387 or later.
In a writable copy of the ouro directory, with an absolute path to the
Ouro executable in O, run

    d=$(mktemp -d)
    python3 generate.py "$d"
    python3 color.py
    for s in run color quant extras probe; do sh "$s.sh" "$O" "$d"; done
    sh seven.sh "$O" "$d"

The last script compares bit traversal, green arithmetic and four ways
to gather DCT inputs. The challenge runs passed 22,347 bit traversal
cases and 54,914 gather cases. Ouro rejected `chip ext.16b` in the
butterfly experiment, so the model uses `chip zip2.2d` for high halves.
The models cover stages of the routines. We measured the integrated C
separately.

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
