# Changelog

## Unreleased

### Changed

- `background::avg()` returns an image of the same type as the input (it was
  always 8-bit). Nothing changes with `CV_8UC1` images.
- **Tests**: 328 checks (they were 310).

### Fixed

- Watershed refinement in `blobsplitting::get()` no longer cuts off the
  ends of long blobs. The unknown region follows the original mask with
  a one-pixel margin (issue #2).
- `contours::get()` in `INTERNAL` mode treats the outside of the image as
  background: a blob on the border of the image has a closed contour, and one
  that fills the image no longer returns an empty contour (issue #1).
- `background::darkest()` and `background::avg()` with 16-bit images returned
  at most 255; `background::avg()` with color images threw a `cv::Exception`.
- `blobSplitting.hpp` compiles again with `_DEBUG_CVL_BLOBSPLITTING_`.

## v4.3 — 2026-12-23

Changes since v4.2. **OpenCV 4 is supported again**, next to OpenCV 5. The
existing calls behave as in v4.2.

### New

- **OpenCV 4 or 5.** `cvl.hpp` accepts both; the test suite passes with 4.15
  and 5.1. Where OpenCV 4 lacks a function CVL falls back:
  - `drawRotatedText()` and `drawDistanceMarker()` use the Hershey font, as in
    v4.1.1, instead of `cv::FontFace`;
  - `threshold::utils::otsu()` computes the threshold itself before OpenCV
    4.12, which has no `cv::thresholdWithMask`. Same threshold as OpenCV on
    9000 test cases.
- **`blobs_t::save()`**: the intensity can also be `"MEAN_MAX"` or
  `"MEAN_MIN"`, which write two columns (the mean, then the peak), and a new
  last argument `area` adds a column with the number of pixels of the blob.
- **Makefile**: `OPENCV_PKG` selects the OpenCV to build with. By default it is
  `opencv5` when `pkg-config` finds it, `opencv4` otherwise.
  The libraries are linked by exact version, so OpenCV 4 and 5 can live in the
  same prefix.

### Changed

- **Tests**: 310 checks (they were 304).

### Fixed

- `enhance::clahe()` with a tiles grid smaller than 1x1 reports an error
  instead of dividing by zero inside OpenCV.

## v4.2 — 2026-12-10

Changes since v4.1.1. **OpenCV 4 is no longer supported**: CVL now uses
functions that only OpenCV 5 has, and `cvl.hpp` refuses to compile with an
older version. One change also alters a result, see **Breaking changes**.

### Changed

- **`threshold::otsu()` with a mask** computes the threshold on the pixels of
  the mask only (`cv::thresholdWithMask` with `THRESH_DRYRUN`). Before, the
  threshold came from the whole image and the mask was only applied to the
  output.
- **`threshold::utils::otsu(src, excludeValue)`** is no longer a hand-written
  Otsu: it calls the new `utils::otsu(src, mask)` with the mask
  `src != excludeValue`. Same threshold as before on 15000 random images,
  except 4 exact ties between two equally good thresholds.
- **`drawRotatedText()`** (and `drawDistanceMarker()`, which uses it) draws
  with `cv::FontFace`: the text is UTF-8 and is centered on its real bounding
  box. `fontScale` and `thickness` keep their meaning and become the pixel
  size (`27 * fontScale`) and the weight (400, 600 or 800) of the font.
- **Tests**: 304 checks (they were 295).

### Breaking changes

- **OpenCV 5 is required.** Including `<cvl/cvl.hpp>` with OpenCV 4 stops with
  `CVL requires OpenCV 5 or later`. v4.1.1 is the last version that compiles
  with OpenCV 4.15.
- `threshold::otsu()` and `threshold::get(..., "OTSU", ...)` called with a
  mask return a different threshold whenever the pixels outside the mask have
  a different distribution from those inside. Without a mask nothing changes.
- `threshold::utils::otsu()` now requires a `CV_8UC1` image (it accepted any
  single-channel type and read it as 8-bit).

## v4.1.1 — 2026-12-10

Changes since v4.1. No change to the public API: the results are the same,
`labeling` and `clustering` are faster, and the library now builds without
warnings also with `-Wconversion`.

### Changed

- **`labeling::get()`** finds the connected components with
  `cv::connectedComponents` instead of the hand-written union-find. Blobs,
  order of the blobs and order of the pixels inside each blob are the same as
  before (checked on 145 random scenes); it takes about half the time.
- **`clustering::NN()`** looks for the neighbors of each blob on a uniform
  spatial grid instead of comparing every pair of blobs. Same clusters in the
  same order; about 8 times faster with 1000 blobs, 180 times with 20000.
- **`utils`**: `grid_t`, and overloads of `medianFirstNNDistance()`,
  `connectedComponents()` and `connectedComponentsMedianFirstNN()` for vectors
  of 2D points with the Euclidean distance, built on the grid. The generic
  versions with a custom distance are unchanged.
- **`-Wconversion`**: every implicit conversion that can lose information is
  now an explicit cast (about 160 places). `make test` and `make test_asan`
  compile with `-Wconversion`, so a new one shows up as a warning.
- **Tests**: 295 checks (they were 242).
- `subpixel`: the minimal strength of the "new" detector is settled at 40, the
  value it has always used; the note about a possible 150 is removed.

### Fixed

- `labeling::get()` with a minimum mass of 0 returned empty blobs together
  with the real ones.
- `threshold` in `"MEDIAN"` and `"PERCENTILE"` mode accumulated the histogram
  through a `float`: the count is now exact also above 16 million pixels.

## v4.1 — 2026-12-10

Changes since v4.0. CVL moves from OpenCV 4 to **OpenCV 5** (developed and
tested on 5.1.0). The sources still compile and pass the whole suite with
OpenCV 4.15, but the Makefile, the README and the install script now target
`opencv5`.

### New

- **`scripts/openCV.sh`**: downloads, builds and installs OpenCV 5 on macOS and
  Linux. It picks the latest 5.x release unless `OPENCV_VERSION` is set,
  installs in `/usr/local` unless `PREFIX` is set, and takes two flags: `--dnn`
  (build the `dnn` module) and `--contrib` (build the `opencv_contrib`
  modules). On macOS Homebrew is used only for the packages that are missing.
- **`denoising::anisotropic()`** is enabled automatically when OpenCV was built
  with the contrib module `ximgproc`: `cvl.hpp` includes
  `<opencv2/ximgproc.hpp>` when `HAVE_OPENCV_XIMGPROC` is defined. Before, the
  caller had to include that header before `<cvl/cvl.hpp>`.
- **Tests**: 242 checks (they were 91). The new blocks compare the numeric
  results of `threshold`, `enhance`, `denoising`, `convert`, the histograms,
  `background`, `deflickering_t`, `labeling`, `contours`, `baricenter`,
  `blobsplitting`, `chessboard`, `subpixel`, `pose`, `resize()` and the image
  I/O against known values on a synthetic scene. The expected values are the
  same with OpenCV 4.15 and 5.1.

### Changed

- **Build**: `pkg-config opencv5` instead of `opencv4` in the Makefile and in
  the README.
- `cvl::log::error()` is declared `[[noreturn]]` (it always ended in
  `abort()`): static analysis no longer reports the code that follows an error
  as reachable.

### Fixed

- **Histograms with OpenCV 5.** `cv::calcHist` now returns a 1xN matrix for a
  1D histogram (it was Nx1). `histogram16bit()` with min/max and
  `convert::from16to8()` in the `LINEAR_MINMAX`, `LINEAR_CUTWINGS` and
  `LINEAR_CUTEXTREMAL` modes walked the bins with `rows` and saw a single bin:
  no error, but for example `LINEAR_MINMAX` produced an image all at 255. The
  bins are now walked with `total()`, which is right with both versions.
- `blobsplitting` in `"ERODE"` mode never returned on a blob that fills its
  bounding box (no pixel had a background neighbour inside the roi), and did
  not erode the pixels on the border of the roi. The work image now has one
  pixel of background around the blob.
- `denoising::bilateralFilter()` called `cv::bilateralFilter` in-place, which
  OpenCV does not support: it always threw.
- `pose::stereoCalibrate()` always threw: it passed `double` points, which
  `cv::stereoCalibrate` does not accept, and the `const` intrinsics of the
  caller as in/out arguments.

### Notes on OpenCV 5

Differences found while porting, for code that uses CVL together with OpenCV:

- The numeric value of the matrix types changed (`CV_8UC3` is 64, it was 16):
  compare types with the `CV_*` macros, never with literal numbers, and do not
  rely on type values saved to file by OpenCV 4 programs.
- The comma initializer `cv::Mat_<double>(3,3) << a, b, c, ...` no longer
  compiles.
- `calib3d` is split into `calib`, `geometry` and `stereo`, `features2d` is
  `features`, and `ml` and `gapi` moved to `opencv_contrib`;
  `<opencv2/opencv.hpp>` still brings in everything CVL needs.
- `cv::putText` and `cv::getTextSize` use a new font engine: the text drawn by
  `drawRotatedText()` and `drawDistanceMarker()` has a different look and a
  slightly different size, still centered on the requested point.
- `cv::findChessboardCornersSB` (`chessboard::get(..., "new")`) returns
  corners that differ from OpenCV 4 by about 0.01 pixel.

## v4.0 — 2026-11-25

Changes since v3.2.5. This is the first public release: the library no longer
depends on MPL, part of the public API has been renamed or merged, and it now
comes with a test suite, static analysis and an example. See
**Breaking changes** before upgrading.

### New

- **Self-contained.** The only dependency is OpenCV 4. The helpers that came
  from MPL (logging, path and file I/O, the column loader, the clustering
  primitives) now live in `utils.hpp`, as `cvl::log`, `cvl::io`, `cvl::loader_t`
  and `cvl::utils`.
- **Include guard**: the single headers refuse to be included directly, the
  entry point is `<cvl/cvl.hpp>`.
- **`enhance`**: gamma correction (`gamma()`, and `"GAMMA"` in `get()`).
- **`blobsplitting`**: the `"ERODE"` and `"FIXED"` modes, next to `"TO_WHITE"`
  and `"TO_DARK"`; the watershed step and the radius of the fixed mode are
  arguments of `get()`.
- **`deflickering_t`**: additive or multiplicative correction, chosen in
  `init()`; the local means are computed once per frame with `getLocalMean()`,
  so a sliding window only pays for the frame that enters it.
- **`blobs_t::save()`**: the intensity written in the last column can be the
  blob maximum (default), `"MIN"` or `"MEAN"`.
- **`contours`**: contour scaling (`scale()`).
- **`opencv`**: `open()` with a resize percentage, `resize()`, `scaleRect()`,
  `scaleLine()`, `shrinkLine()`, `getTopRightPoint()`, `drawRotatedText()`,
  `drawDistanceMarker()`.
- **Example**: `src/main.cpp`, built with `make example`. It needs no input
  data.
- **Tooling**: `make test` and `make test_asan` (91 checks on synthetic
  inputs), `make lint` (`cppcheck` + `clang-tidy`).

### Changed

- **Error handling is uniform**: every error goes through `cvl::log::error()`,
  which prints `cvl::<module>::<function>() error: ...` to `stderr` and calls
  `abort()`. Before, some paths called `exit()` and some `abort()`.
- **Input validation**: empty images, wrong image types, masks of the wrong
  size, unknown algorithm names and out-of-range arguments are now reported
  instead of reaching OpenCV or reading out of bounds.
- `labeling::get()` keeps its labels in one contiguous matrix instead of
  allocating one row at a time.
- Every free function is `inline`: the headers can be included in more than one
  translation unit.
- The library builds without warnings with `-Wall -Wextra -Wpedantic -Wshadow`.
- Uniform layout of the headers (banners, section order, naming); see the
  conventions at the top of each file.

### Fixed

- `colors::getRGBHex()` returned the red and blue channels swapped: the palette
  is BGR and was converted as if it were RGB.
- `convert::from16to8()` in `"UPPER"` mode rounded instead of taking the high
  byte (384 gave 2 instead of 1).
- `drawParabola()` cast out-of-range values to `int` (undefined behavior with
  large coefficients).
- `subpixel`: the second constructor of the detector parameters left some
  fields uninitialized.
- `enhance::unsharpMask()` on a vector of images used different defaults from
  the single-image version.
- `pose`: `recoverPose()`, `solvePnP()` and `stereoCalibrate()` took their
  output matrices by value, so the computed poses never reached the caller.

### Breaking changes

- **MPL is gone.** `blob_t` no longer derives from `mpl::graph::node_t`, and
  the headers no longer include `<mpl/...>`. Code that relied on those includes
  coming in through CVL must include them itself.
- **Headers removed**:
  - `targetMass.hpp`: `cvl::targetmass` is merged into `cvl::blobsplitting`
    (`"ERODE"`, `"FIXED"` and the iterative modes of `get()`);
  - `subpixelNew.hpp`: merged into `subpixel.hpp`, the detector is reached
    through `subpixel::get(..., "new")`;
  - `features.hpp`: `cvl::features::findCircles()` is removed, call
    `cv::HoughCircles()` directly.
- **`blobsplitting::get()`** takes two more arguments, `useWatershed` and
  `radius`, before `labelingNeighboursType`.
- **Deflickering**: the global class `asDeflickering` is now
  `cvl::deflickering_t`, with a new interface:
  `init(deflickerTime, deflickerMatrixSize, mode)`, `getLocalMean(image)` and
  `deflicker(images, localMeans, output)`. It no longer loads a mask or keeps
  the image list.
- **`enhance::unsharpMask()`** on a vector of images now has `amount = 3` as
  default, like the single-image version (it was 1).
- **Renames**:
  - `blobs_t::getBarycenters()` is `getBaricenters()`;
  - the namespace `cvl::util` is `cvl::utils`;
  - `mpl::loader` and `mpl::loader::data` are `cvl::loader_t` and
    `cvl::loader_t::data_t`.
- **`convert::from16to8()`** in `"UPPER"` mode gives different values where the
  low byte is 128 or more (see **Fixed**).
- **`colors::getRGBHex()`** now returns the correct `#RRGGBB` string: callers
  that compensated for the swapped channels must stop doing so.
- Include only `<cvl/cvl.hpp>`: the single headers refuse to be included
  directly.

### Known limitations

See [TODO.md](TODO.md) (in Italian). In short: not thread-safe, `enhance` and
`denoising` are only smoke-tested, and the chessboard detection and the stereo
pose functions have no tests yet.
