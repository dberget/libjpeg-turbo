libjpeg-turbo with optimized Arm color conversion and resampling
================================================================

This fork optimizes Arm NEON JPEG compression and decompression. The
public API is unchanged.

On an Apple M3 Pro, **51 of 54 NEON routines** beat upstream by at least
1% in both runs of the common sweep. Two inverse DCT routines cleared
that threshold on mixed photo blocks. The last routine, sample conversion,
gained 2.7–2.8% on a repeated block called directly, 0.6% through the
sweep wrapper and essentially nothing on consecutive blocks.

Standalone fast forward DCT gained **3.0%**. The fused sample conversion
and fast DCT path gained **14–15%** over separate upstream calls.
Complete in-memory RGB compression was **13–19% faster** on the small
testorig photo and **12–23% faster** on synthetic noise than upstream
a09e1684. JPEG bytes matched. These ranges cover two quality levels,
two DCT methods and both library load orders on this machine.

See [measurements, reproduction steps and Ouro experiments](benchmarks/arm/).
The [earlier sweep](ARM-BENCHMARKS.md) and RGBX benchmarks below describe
previous revisions.

## RGBX compression

* [RGBX/RGBA to grayscale](simd/arm/jcgray-neon.c) splits each fixed-point
  coefficient into high and low bytes and uses two unsigned dot products to
  compute luminance. This path requires a compiler target that defines
  `__ARM_FEATURE_DOTPROD`. Other little-endian AArch64 NEON targets use the shared 16-bit luma calculation.
* [RGBX/RGBA to YCbCr](simd/arm/jccolor-neon.c) computes R − G and B − G once
  and reuses them for all three output planes. This keeps the arithmetic in
  16-bit lanes and works with baseline AArch64 NEON.

## Benchmark results

We compared the [grayscale change](https://github.com/dberget/libjpeg-turbo/commit/989f6251)
and the [combined fork](https://github.com/dberget/libjpeg-turbo/commit/ad0f42c2)
with [upstream a09e1684](https://github.com/libjpeg-turbo/libjpeg-turbo/commit/a09e1684e478f24a7d37b2413e4e4367b0157541)
on one Apple M3 Pro performance core using Apple Clang 21.0.0, Release builds
(`-O3 -DNDEBUG`), and ARM64 SIMD. The grayscale measurements were taken before
the color change. All benchmark inputs used RGBX.

**Complete JPEG compression.** Each range shows the increase in JPEGs encoded
per CPU cycle across quality settings 75 and 95 and two runs with the library
load order reversed. Timing includes compressor setup through destruction,
with input and output in memory.

| Input | Grayscale | Color 4:2:0 | Color 4:4:4 |
|---|---:|---:|---:|
| testorig.ppm, 227 × 149 | +5.56% to +7.60% | +12.02% to +13.43% | +6.67% to +8.85% |
| Same image tiled, 1920 × 1080 | +3.40% to +4.36% | +9.23% to +11.81% | +4.97% to +7.06% |
| Synthetic, 1920 × 1080 | +2.62% to +4.10% | +7.58% to +10.36% | +3.56% to +5.07% |

**Conversion alone.** Each cell shows the speedup over upstream in the first
and second runs, using the best cycle count for each implementation. Sizes
refer to RGBX input bytes.

| Row size | Grayscale | YCbCr |
|---|---:|---:|
| ~32 B | 1.775× / 1.809× | 1.544× / 1.531× |
| 16–300 B | 1.686× / 1.723× | 1.957× / 1.878× |
| ~1 KB | 1.840× / 1.878× | 2.005× / 1.989× |
| ~4 KB | 1.672× / 1.675× | 2.090× / 2.086× |
| 100 KB | 1.624× / 1.625× | 2.246× / 2.248× |
| 10 MB | 1.626× / 1.626× | 2.249× / 2.250× |

The encoder tests alternated implementations and used the median of paired
cycle ratios after four warmups. Each case had 51 performance-core pairs
except one tiled grayscale run at quality 75, which had 16. The small
grayscale image showed more timing noise. These measurements cover one
processor, one photo and synthetic data. Results will vary with image
content, compiler and CPU.

Both converters matched upstream for all 16,777,216 RGB triples with two
different fourth-byte values. Every benchmark JPEG matched byte for byte.
The combined fork passed all 212 tests in this build configuration.


### YCbCr to RGBX decoding

The [decoder change](https://github.com/dberget/libjpeg-turbo/commit/6f0f0420)
uses Ouro's two-table packing strategy. One register holds red and blue.
The other holds opaque alpha and green. Two NEON table lookups emit eight
pixels. Changing the lookup indices also covers BGRX, XBGR, XRGB and the
corresponding alpha formats. This path requires little-endian AArch64 NEON
and works without the dot-product extension.

The converter alone was about 16% faster on large rows. The effect on
complete decoding was much smaller and some cases were slower. These are
RGBX measurements on the same M3 Pro against upstream a09e1684. Row sizes
count Y, Cb and Cr together. The first table compares best cycle counts.
The second shows changes in median paired throughput, including decoder
setup and destruction, with default fancy upsampling and in-memory I/O.
Merged upsampling bypasses this converter.

| RGBX conversion input | Upstream loaded first | Fork loaded first |
|---|---:|---:|
| ~32 B | 1.279× | 1.259× |
| 16–300 B | 1.269× | 1.147× |
| 1 KB | 1.207× | 1.164× |
| 4 KB | 1.163× | 1.159× |
| 100 KB | 1.159× | 1.158× |
| 10 MB | 1.163× | 1.162× |


| Full RGBX decode | Sampling | First Q75 / Q95 | Reverse Q75 / Q95 |
|---|---|---:|---:|
| testorig 227×149 | 4:2:0 | +0.47% / +0.84% | +1.01% / +0.63% |
| testorig 227×149 | 4:4:4 | +0.76% / +1.00% | +0.52% / -0.65% |
| Tiled testorig 1080p | 4:2:0 | +1.60% / +0.84% | +1.16% / +1.00% |
| Tiled testorig 1080p | 4:4:4 | +0.05% / +0.16% | +0.06% / +0.20% |
| Synthetic 1080p | 4:2:0 | +0.62% / +0.54% | +0.53% / +0.49% |
| Synthetic 1080p | 4:4:4 | +0.60% / -0.14% | +0.21% / +0.61% |


Background
==========

libjpeg-turbo is a JPEG image codec that uses SIMD instructions to accelerate
baseline and progressive JPEG compression and decompression on systems with
common CPU architectures.  On such systems, libjpeg-turbo is generally 2-6x as
fast as libjpeg, all else being equal.  On other types of systems,
libjpeg-turbo can still outperform libjpeg by a significant amount, by virtue
of its highly-optimized Huffman coding routines.  In many cases, the
performance of libjpeg-turbo rivals that of proprietary high-speed JPEG codecs.

libjpeg-turbo implements both the traditional libjpeg API as well as the less
powerful but more straightforward TurboJPEG API.  libjpeg-turbo also features
colorspace extensions that allow it to compress from/decompress to 32-bit and
big-endian pixel buffers (RGBX, XBGR, etc.)

libjpeg-turbo was originally based on libjpeg/SIMD, an MMX-accelerated
derivative of libjpeg v6b developed by Miyasaka Masaru.  The TigerVNC and
VirtualGL projects made numerous enhancements to the codec in 2009, and in
early 2010, libjpeg-turbo spun off into an independent project, with the goal
of making high-speed JPEG compression/decompression technology available to a
broader range of users and developers.  libjpeg-turbo is an ISO/IEC and ITU-T
reference implementation of the JPEG standard.

More information about libjpeg-turbo can be found at
<https://libjpeg-turbo.org>.


Funding
=======

libjpeg-turbo is an independent open source project, but we rely on patronage
and funded development in order to maintain that independence.  The easiest way
to ensure that libjpeg-turbo remains community-focused and free of any one
organization's agenda is to
[sponsor our project through GitHub](https://github.com/sponsors/libjpeg-turbo).
All sponsorship money goes directly toward funding the labor necessary to
maintain libjpeg-turbo, support the user community, and implement bug fixes and
strategically important features.

[![Sponsor libjpeg-turbo](https://img.shields.io/github/sponsors/libjpeg-turbo?label=Sponsor&logo=GitHub)](https://github.com/sponsors/libjpeg-turbo)


License
=======

libjpeg-turbo is covered by two compatible BSD-style open source licenses.
Refer to [LICENSE.md](LICENSE.md) for a roll-up of license terms.


Building libjpeg-turbo
======================

Refer to [BUILDING.md](BUILDING.md) for complete instructions.


Using libjpeg-turbo
===================

libjpeg-turbo includes two APIs that can be used to compress and decompress
JPEG images:

- **TurboJPEG API**<br>
  This API provides an easy-to-use interface for compressing and decompressing
  JPEG images in memory.  It also provides some functionality that would not be
  straightforward to achieve using the underlying libjpeg API, such as
  generating planar YUV images and performing multiple simultaneous lossless
  transforms on an image.  The TurboJPEG API is recommended for first-time
  users of libjpeg-turbo.  Refer to [tjcomp.c](src/tjcomp.c),
  [tjdecomp.c](src/tjdecomp.c), [tjtran.c](src/tjtran.c),
  [TJComp.java](jna/TJComp.java), [TJDecomp.java](jna/TJDecomp.java), and
  [TJTran.java](jna/TJTran.java) for examples of its usage and to
  <https://libjpeg-turbo.org/Documentation/Documentation> for API
  documentation.

- **libjpeg API**<br>
  This is the de facto industry-standard API for compressing and decompressing
  JPEG images.  It is more difficult to use than the TurboJPEG API but also
  more powerful.  The libjpeg API implementation in libjpeg-turbo is both
  API/ABI-compatible and mathematically compatible with libjpeg v6b.  It can
  also optionally be configured to be API/ABI-compatible with libjpeg v7 and v8
  (see below.)  Refer to [cjpeg.c](src/cjpeg.c) and [djpeg.c](src/djpeg.c) for
  examples of its usage and to [libjpeg.txt](doc/libjpeg.txt) for API
  documentation.

There is no significant performance advantage to either API when both are used
to perform similar operations.

Colorspace Extensions
---------------------

libjpeg-turbo includes extensions that allow JPEG images to be compressed
directly from (and decompressed directly to) buffers that use BGR, BGRX,
RGBX, XBGR, and XRGB pixel ordering.  This is implemented with ten new
colorspace constants:

    JCS_EXT_RGB   /* red/green/blue */
    JCS_EXT_RGBX  /* red/green/blue/x */
    JCS_EXT_BGR   /* blue/green/red */
    JCS_EXT_BGRX  /* blue/green/red/x */
    JCS_EXT_XBGR  /* x/blue/green/red */
    JCS_EXT_XRGB  /* x/red/green/blue */
    JCS_EXT_RGBA  /* red/green/blue/alpha */
    JCS_EXT_BGRA  /* blue/green/red/alpha */
    JCS_EXT_ABGR  /* alpha/blue/green/red */
    JCS_EXT_ARGB  /* alpha/red/green/blue */

Setting `cinfo.in_color_space` (compression) or `cinfo.out_color_space`
(decompression) to one of these values will cause libjpeg-turbo to read the
red, green, and blue values from (or write them to) the appropriate position in
the pixel when compressing from/decompressing to an RGB buffer.

Your application can check for the existence of these extensions at compile
time with:

    #ifdef JCS_EXTENSIONS

At run time, attempting to use these extensions with a libjpeg implementation
that does not support them will result in a "Bogus input colorspace" error.
Applications can trap this error in order to test whether run-time support is
available for the colorspace extensions.

When using the RGBX, BGRX, XBGR, and XRGB colorspaces during decompression, the
X byte is undefined, and in order to ensure the best performance, libjpeg-turbo
can set that byte to whatever value it wishes.  If an application expects the X
byte to be used as an alpha channel, then it should specify `JCS_EXT_RGBA`,
`JCS_EXT_BGRA`, `JCS_EXT_ABGR`, or `JCS_EXT_ARGB`.  When these colorspace
constants are used, the X byte is guaranteed to be 0xFF, which is interpreted
as opaque.

Your application can check for the existence of the alpha channel colorspace
extensions at compile time with:

    #ifdef JCS_ALPHA_EXTENSIONS

[jcstest.c](src/jcstest.c), located in the libjpeg-turbo source tree,
demonstrates how to check for the existence of the colorspace extensions at
compile time and run time.

libjpeg v7 and v8 API/ABI Emulation
-----------------------------------

With libjpeg v7 and v8, new features were added that necessitated extending the
compression and decompression structures.  Unfortunately, due to the exposed
nature of those structures, extending them also necessitated breaking backward
ABI compatibility with previous libjpeg releases.  Thus, programs that were
built to use libjpeg v7 or v8 did not work with libjpeg-turbo, since it is
based on the libjpeg v6b code base.  Although libjpeg v7 and v8 are not
as widely used as v6b, enough programs (including a few Linux distros) made
the switch that there was a demand to emulate the libjpeg v7 and v8 ABIs
in libjpeg-turbo.  It should be noted, however, that this feature was added
primarily so that applications that had already been compiled to use libjpeg
v7+ could take advantage of accelerated baseline JPEG encoding/decoding
without recompiling.  libjpeg-turbo does not claim to support all of the
libjpeg v7+ features, nor to produce identical output to libjpeg v7+ in all
cases (see below.)

By passing an argument of `-DWITH_JPEG7=1` or `-DWITH_JPEG8=1` to `cmake`, you
can build a version of libjpeg-turbo that emulates the libjpeg v7 or v8 ABI, so
that programs that are built against libjpeg v7 or v8 can be run with
libjpeg-turbo.  The following section describes which libjpeg v7+ features are
supported and which aren't.

### Support for libjpeg v7 and v8 Features

#### Fully supported

Note that these features are supported regardless of whether libjpeg v7 or v8
API/ABI emulation is enabled.

- **libjpeg API: IDCT scaling extensions in decompressor**<br>
  libjpeg-turbo supports IDCT scaling with scaling factors of 1/8, 1/4, 3/8,
  1/2, 5/8, 3/4, 7/8, 9/8, 5/4, 11/8, 3/2, 13/8, 7/4, 15/8, and 2/1 (only 1/4
  and 1/2 are SIMD-accelerated.)

- **libjpeg API: Arithmetic coding**

- **libjpeg API: In-memory source and destination managers**<br>
  See notes below.

- **cjpeg: Separate quality settings for luminance and chrominance**<br>
  Note that the libpjeg v7+ API was extended to accommodate this feature only
  for convenience purposes.  It has always been possible to implement this
  feature with libjpeg v6b (see rdswitch.c for an example.)

- **cjpeg: 32-bit BMP support**

- **cjpeg: `-rgb` option**

- **jpegtran: Lossless cropping**

- **jpegtran: `-perfect` option**

- **jpegtran: Forcing width/height when performing lossless crop**

- **rdjpgcom: `-raw` option**

- **rdjpgcom: Locale awareness**


#### Not supported

NOTE:  As of this writing, extensive research has been conducted into the
usefulness of DCT scaling as a means of data reduction and SmartScale as a
means of quality improvement.  Readers are invited to peruse the research at
<https://libjpeg-turbo.org/About/SmartScale> and draw their own conclusions,
but it is the general belief of our project that these features have not
demonstrated sufficient usefulness to justify inclusion in libjpeg-turbo.

- **libjpeg API: DCT scaling in compressor**<br>
  `cinfo.scale_num` and `cinfo.scale_denom` are silently ignored.
  There is no technical reason why DCT scaling could not be supported when
  emulating the libjpeg v7+ API/ABI, but without the SmartScale extension (see
  below), only scaling factors of 1/2, 8/15, 4/7, 8/13, 2/3, 8/11, 4/5, and
  8/9 would be available, which is of limited usefulness.

- **libjpeg API: SmartScale**<br>
  `cinfo.block_size` is silently ignored.
  SmartScale is an extension to the JPEG format that allows for DCT block
  sizes other than 8x8.  Providing support for this new format would be
  feasible (particularly without full acceleration.)  However, until/unless
  the format becomes either an official industry standard or, at minimum, an
  accepted solution in the community, we are hesitant to implement it, as
  there is no sense of whether or how it might change in the future.  It is
  our belief that SmartScale has not demonstrated sufficient usefulness as a
  lossless format nor as a means of quality enhancement, and thus our primary
  interest in providing this feature would be as a means of supporting
  additional DCT scaling factors.

- **libjpeg API: Fancy downsampling in compressor**<br>
  `cinfo.do_fancy_downsampling` is silently ignored.
  This requires the DCT scaling feature, which is not supported.

- **jpegtran: Scaling**<br>
  This requires both the DCT scaling and SmartScale features, which are not
  supported.

- **Lossless RGB JPEG files**<br>
  This requires the SmartScale feature, which is not supported.

### What About libjpeg v9?

libjpeg v9 introduced yet another field to the JPEG compression structure
(`color_transform`), thus making the ABI backward incompatible with that of
libjpeg v8.  This new field was introduced solely for the purpose of supporting
lossless SmartScale encoding.  Furthermore, there was actually no reason to
extend the API in this manner, as the color transform could have just as easily
been activated by way of a new JPEG colorspace constant, thus preserving
backward ABI compatibility.

Our research (see link above) has shown that lossless SmartScale does not
generally accomplish anything that can't already be accomplished better with
existing, standard lossless formats.  Therefore, at this time it is our belief
that there is not sufficient technical justification for software projects to
upgrade from libjpeg v8 to libjpeg v9, and thus there is not sufficient
technical justification for us to emulate the libjpeg v9 ABI.

In-Memory Source/Destination Managers
-------------------------------------

By default, libjpeg-turbo 1.3 and later includes the `jpeg_mem_src()` and
`jpeg_mem_dest()` functions, even when not emulating the libjpeg v8 API/ABI.
Previously, it was necessary to build libjpeg-turbo from source with libjpeg v8
API/ABI emulation in order to use the in-memory source/destination managers,
but several projects requested that those functions be included when emulating
the libjpeg v6b API/ABI as well.  This allows the use of those functions by
programs that need them, without breaking ABI compatibility for programs that
don't, and it allows those functions to be provided in the "official"
libjpeg-turbo binaries.

Note that, on most Un*x systems, the dynamic linker will not look for a
function in a library until that function is actually used.  Thus, if a program
is built against libjpeg-turbo 1.3+ and uses `jpeg_mem_src()` or
`jpeg_mem_dest()`, that program will not fail if run against an older version
of libjpeg-turbo or against libjpeg v7- until the program actually tries to
call `jpeg_mem_src()` or `jpeg_mem_dest()`.  Such is not the case on Windows.
If a program is built against the libjpeg-turbo 1.3+ DLL and uses
`jpeg_mem_src()` or `jpeg_mem_dest()`, then it must use the libjpeg-turbo 1.3+
DLL at run time.

Both cjpeg and djpeg have been extended to allow testing the in-memory
source/destination manager functions.  See their respective man pages for more
details.


Mathematical Compatibility
==========================

For the most part, libjpeg-turbo should produce identical output to libjpeg
v6b.  There are two exceptions:

1. When decompressing a JPEG image that uses 4:4:0 chrominance subsampling, the
outputs of libjpeg v6b and libjpeg-turbo can differ because libjpeg-turbo
implements a "fancy" (smooth) 4:4:0 upsampling algorithm and libjpeg did not.

2. When using the floating point DCT/IDCT, the outputs of libjpeg v6b and
libjpeg-turbo can differ for the following reasons:

    - The SSE/SSE2 floating point DCT implementation in libjpeg-turbo is ever
      so slightly more accurate than the implementation in libjpeg v6b, but not
      by any amount perceptible to human vision (generally in the range of 0.01
      to 0.08 dB gain in PNSR.)

    - When not using the SIMD extensions, libjpeg-turbo uses the more accurate
      (and slightly faster) floating point IDCT algorithm introduced in libjpeg
      v8a as opposed to the algorithm used in libjpeg v6b.  It should be noted,
      however, that this algorithm basically brings the accuracy of the
      floating point IDCT in line with the accuracy of the accurate integer
      IDCT.  The floating point DCT/IDCT algorithms are mainly a legacy
      feature, and they do not produce significantly more accuracy than the
      accurate integer algorithms.  (To put numbers on this, the typical
      difference in PNSR between the two algorithms is less than 0.10 dB,
      whereas changing the quality level by 1 in the upper range of the quality
      scale is typically more like a 1.0 dB difference.)

    - If the floating point algorithms in libjpeg-turbo are not implemented
      using SIMD instructions on a particular platform, then the accuracy of
      the floating point DCT/IDCT can depend on the compiler settings.

While libjpeg-turbo does emulate the libjpeg v8 API/ABI, under the hood it is
still using the same algorithms as libjpeg v6b, so there are several specific
cases in which libjpeg-turbo cannot be expected to produce the same output as
libjpeg v8:

- When decompressing using scaling factors of 1/2 and 1/4, because libjpeg v8
  implements those scaling algorithms differently than libjpeg v6b does, and
  libjpeg-turbo's SIMD extensions are based on the libjpeg v6b behavior.

- When using chrominance subsampling, because libjpeg v8 implements this
  with its DCT/IDCT scaling algorithms rather than with a separate
  downsampling/upsampling algorithm.  In our testing, the subsampled/upsampled
  output of libjpeg v8 is less accurate than that of libjpeg v6b for this
  reason.

- When decompressing using a scaling factor > 1 and merged (AKA "non-fancy" or
  "non-smooth") chrominance upsampling, because libjpeg v8 does not support
  merged upsampling with scaling factors > 1.


Performance Pitfalls
====================

Restart Markers
---------------

The optimized Huffman decoder in libjpeg-turbo does not handle restart markers
in a way that makes the rest of the libjpeg infrastructure happy, so it is
necessary to use the slow Huffman decoder when decompressing a JPEG image that
has restart markers.  This can cause the decompression performance to drop by
as much as 20%, but the performance will still be much greater than that of
libjpeg.  Many consumer packages, such as Photoshop, use restart markers when
generating JPEG images, so images generated by those programs will experience
this issue.

Fast Integer Forward DCT at High Quality Levels
-----------------------------------------------

The algorithm used by the SIMD-accelerated quantization function cannot produce
correct results whenever the fast integer forward DCT is used along with a JPEG
quality of 98-100.  Thus, libjpeg-turbo must use the non-SIMD quantization
function in those cases.  This causes performance to drop by as much as 40%.
It is therefore strongly advised that you use the accurate integer forward DCT
whenever encoding images with a JPEG quality of 98 or higher.


Memory Debugger Pitfalls
========================

Valgrind and Memory Sanitizer (MSan) can generate false positives
(specifically, incorrect reports of uninitialized memory accesses) when used
with libjpeg-turbo's SIMD extensions.  There are two ways to work around this
when testing libjpeg-turbo with Valgrind, MSan, or other memory debuggers:

1. Disable the SIMD extensions, either by passing an argument of
   `-DWITH_SIMD=0` to `cmake` when configuring the build or by setting the
   environment variable `JSIMD_FORCENONE` to `1` at run time.
2. Define the `ZERO_BUFFERS` preprocessor macro (for instance, by adding
   `-DZERO_BUFFERS=1` to `CMAKE_C_FLAGS`.)
