# CVL test suite

`test_cvl.cpp` is a single self-contained executable, built and run with
`make test` from the repository root. It creates its own inputs (synthetic
images and small text files in a `mkdtemp` temp dir) and asserts on the result;
on failure it prints `FAIL <file>:<line>  <condition>` and exits non-zero.

## Two kinds of test

Not every check is equally strong. Each assertion falls into one of two classes:

- **Oracle** — the input is chosen so that the correct output is known
  analytically, and the test asserts the *exact* value (e.g. the median of
  `{10,20,30,40,50}` is `30`). A regression that changes the result fails.
- **Property / smoke** — the exact output is not known (or not meaningful), so
  the test asserts a weaker invariant: "the output is binary", "the size/type is
  preserved", "the value stays in range", or simply "it does not crash / does not
  trigger undefined behavior". These catch crashes and gross regressions but
  **not** subtle numerical errors.

The distinction matters: a green suite means "no crash and no gross regression",
which is *not* the same as "every algorithm is numerically correct". The
property/smoke areas are the ones most worth strengthening with real
ground-truth data later.

## Value regression blocks

The `test_values_*` functions run the library on one deterministic synthetic
scene (`makeScene()`: a ramp with noise, two touching bright circles, a bright
rectangle and a dark circle) and compare the results with known numbers:
thresholds, pixel sums, blob masses, baricenters, poses. The expected values
were obtained once with OpenCV 5.1 (and are the same with OpenCV 4.15), so
they are a regression lock rather than a proof of correctness: integer-exact
operations are compared exactly, the ones that go through floating point
filters with a relative tolerance of 0.2% (`near()`), so that a different SIMD
path does not break the suite while a real change of behaviour does. Where the
answer is known analytically (pose ground truth, chessboard corner positions,
the erosion of two bridged squares, lossless I/O round trips) the test checks
against that instead.

They exist because of the OpenCV 5 port: `cv::calcHist` changed the shape of
its 1D result and only one check of the old suite noticed.

## Coverage by module

| Module / function | Kind | What is actually checked |
| --- | --- | --- |
| `labeling::get` | Oracle | 2 diagonal pixels → 2 blobs (4-conn) / 1 blob (8-conn); a 3-blob scene → labels in row-major baricenter order |
| `blobs_t::finalize` | Oracle | baricenters computed, then labels reassigned 0,1,2 in row-major order |
| `background` (MEDIAN/MODA/AVG/LIGHTEST/DARKEST/NONE/FIXED) | Oracle | per-pixel result of constant frames `{10,20,30,40,50}`; **regression: LIGHTEST/DARKEST/AVG on 16 bit and color frames** (DARKEST and AVG saturated at 255 with 16 bit, AVG used to throw with color) |
| `baricenter::get` (GEOMETRIC, MAX_INTENSITY) | Oracle | single pixel `(5,7)` → `(5.5,7.5)` (+0.5 convention) |
| `contours::get` | Oracle | filled 3×3 square → 8 internal / 12 external boundary pixels; **regression: a 6×6 square that fills the image, or touches its corner, has 20 internal pixels** (the full one used to return none) |
| `convert::from16to8` (LINEAR_MINMAX, UPPER, LOWER) | Oracle | min→0, max→255; UPPER returns `(INF,INF)`; `0x01FF` → exact high byte `1` (UPPER) and low byte `255` (LOWER) |
| `clustering::NN` | Oracle | 4 points in two far-apart pairs → 2 clusters of 2 |
| `utils` grid overloads (`medianFirstNNDistance`, `connectedComponents`) | Oracle | on 6 point sets (random, duplicates, collinear, coincident, groups, lattice) the grid gives exactly the median distance and the clusters of the brute-force version, also with a zero, negative or infinite distance; empty and single-point sets |
| `labeling::get` (details) | Oracle | a "U" whose arms join on the last row is one blob; pixels listed row by row with the intensity of the original; minimum mass (0 returns no empty blob); empty mask; offset on a crop |
| `colors` (`RGBtoHex`, `BGRtoHex`, `getRGBHex`, `get`), `utils::decToHex` | Oracle | `RGBtoHex(255,0,0)=="#FF0000"`, `get("red")==(0,0,255)` BGR, `decToHex(0)=="00"`; **regression: `getRGBHex("red")=="#FF0000"`** (before the fix the BGR palette went through `RGBtoHex` and came out with R/B swapped) |
| `utils::median` | Oracle | `{3,1,2}→2`, `{4,1,3,2}→2.5` |
| `io::basename/subdirName/isToSkip` | Oracle | exact string / bool results; **regression: `subdirName("a/b.png")=="a"`** (top-level relative dirs used to return `""`) |
| `io::expandPath` | Property | a path with `//` and `/./` inside the temp dir is normalized and the file stays reachable via `fopen` |
| `opencv`: `minEnclosureRoi`, `shrinkLine`, `scaleLine`, `getTopRightPoint`, `histogram8bit/16bit` | Oracle | union rect; endpoint math; **`scaleLine` guards the int-midpoint fix**; exact histogram bins and 16-bit min/max |
| `loader_t`, `corners_t`, `chessboard_t` | Oracle | text files with known columns → exact parsed values, frame grouping |
| `blob_t::draw*` | Oracle (property) | `drawMask` sets exactly `size()` pixels; `blobs_t::getBaricenters` returns one point |
| `threshold::get` (all 6 algos) | Property + Regression | output is strictly binary; on the scene, exact threshold value and pixel sum of every algorithm, with and without mask / skipped value; `utils::otsu/moda/median/percentile` |
| `blobsplitting::get` (TO_WHITE, TO_DARK, watershed, FIXED, ERODE) | Property + Oracle | a bridged double-square splits into 2 non-empty blobs; watershed recovers both ends of a thin bar in either polarity and keeps the empty corner of an L in the background; FIXED gives two 7×7 squares on the baricenters; **regression: ERODE returns on a blob that fills its bounding box**; ERODE on two bridged 11×11 squares → two blobs of 53 pixels with the expected roi and baricenter |
| `subpixel::get` ("old") | Property + Oracle | refined corner lands within 1 px of the true saddle; on a synthetic 7×5 chessboard every refined corner is within 0.05 px of its grid position |
| `subpixel::get` ("new") | Smoke | runs without crashing, keeps the corner count |
| `chessboard::get` (checkerboard "old"/"new", circles) | Oracle | synthetic 7×5 board: 35 corners, each on a distinct grid corner within 0.5 px; asymmetric 4×5 circles grid: 20 centers with the expected mean |
| `pose::solvePnP` / `stereoCalibrate` / `recoverPose` | Oracle | synthetic stereo pair projected from a known pose: rotation and translation match the ground truth (`recoverPose`: translation direction, norm = `camDistance`); **regression: `stereoCalibrate` used to throw** |
| `deflickering` (ADDITIVE, MULTIPLICATIVE) | Oracle + Regression | constant frames `{100,110,90,105,95}`, window 3 → exactly `{100,100,102,97,97}` in both modes, also with output == input; pixel sums on 7 frames that really differ |
| `background` on non-constant frames, `bucket` | Regression | exact pixel sums on 7 frames with a moving blob |
| `enhance::get` ("GAMMA") | Oracle | `gamma 2.0` maps `0/64/255` to `0/128/255` |
| `enhance::get` (all algos), `utils::auto_alpha_beta` (8 and 16 bit) | Regression | pixel sum of every algorithm on the scene; alpha/beta from the 256 and 65536 bin histograms |
| `denoising::get` (all algos), `blur`, `bilateralFilter` | Regression | pixel sums on the scene (exact for the rank/morphological filters); **regression: `bilateralFilter` used to throw** |
| `convert::from16to8` (all modes), `histogram8bit/16bit` | Regression | alpha/beta and pixel sum of every mode; histogram size, total, min/max, skipped value and mask; **regression: 1D histograms are 1xN with OpenCV 5** |
| `labeling`, `contours`, `baricenter` (all 5 algos) | Regression | blob masses, roi and baricenters of the scene; contour pixel counts |
| `blobs_t::save` | Oracle | exact output line for the default, `MAX`, `MIN`, `MEAN`, `MEAN_MAX` and `MEAN_MIN` intensity columns, with and without the area column |
| `enhance::clahe` with an empty grid | Death | a 0x8 or 8x0 grid ends in `abort()` (checked in a forked process) |
| `resize`, `scaleRect`, `save`, `open`, `open16bitC1` | Oracle | output sizes; PNG 8/16 bit, TIFF 16 bit and BGR PNG round-trip bit by bit with the same type |
| `drawParabola`, `drawString`, `drawNumber`, `draw::dashedCircle`, `draw::cross` | Smoke + Regression | run on a real canvas without crashing (`drawParabola` with huge coefficients); exact pixel sum of a canvas without text |
| `threshold::otsu` with a mask, `utils::otsu` | Oracle | image with two halves of two gray levels each: the threshold of the whole image separates the halves, the one of a masked half separates its two levels; empty mask → 0; output zero outside the mask, also in place; excluded value |
| `drawRotatedText`, `drawDistanceMarker` | Smoke + Property | no crash; rotated text is drawn and centered on the requested point at 0°, 30° and 90° (the glyphs depend on the OpenCV version) |

## Not tested (and why)

These are deliberately left out; they need resources or data the suite cannot
synthesize in-process:

- **`pose::*` and `chessboard::get` on real data** — both are now checked on
  synthetic inputs with a known answer (see the table), which proves the
  plumbing and the conventions but is not representative of real calibration
  images (blur, perspective, uneven lighting).
- **`window_t`** — GUI, needs a display/highgui backend. Only its *compile-time*
  contract is verified elsewhere (copy ctor/assignment are `= delete`, so copying
  a window is a compile error).
- **`expandPath` with `~` / absolute expansion** — it depends on `$HOME`/cwd;
  only its normalization has a property test (see the table). Lossy formats
  (JPEG) are not round-tripped.
- **Error paths** — every `cvl::log::error()` call ends in `abort()`,
  so bad-argument / empty-input branches cannot be exercised from inside the same
  process without forking (only the grid check of `enhance::clahe` is, through
  the `aborts()` helper). The other validation checks (empty blob collections,
  non-CV_8UC1 inputs, empty loader column lists, and the 2026-07-16 additions:
  deflicker time/local means mismatch, `threshold::*` mask validation, `starflag` type
  check, `corners_t` frame bound, `contours::get` mode validation) are
  therefore unverified by the suite. They were each exercised manually with
  standalone programs during the review (clear message + abort confirmed).
- **Correctness of the filters** — `enhance` and `denoising` are locked by the
  regression values (a change is detected), but those values are not
  hand-verified references: they say "same as before", not "right".
- **Randomness** — `colors::getRandom` / `getRandomColor` now share a seeded
  `std::mt19937` (`cvl::utils::rng`), but the suite does not assert on the random
  values themselves.

## Sanitizer runs

The suite runs clean under AddressSanitizer + UndefinedBehaviorSanitizer:

```sh
make test_asan
```

Static analysis (cppcheck on every header, then clang-tidy with the checks of
`.clang-tidy`) also runs clean, and any finding is an error:

```sh
make lint
```

Note on OpenCL: on macOS the Apple Intel GPU OpenCL driver crashes
intermittently during kernel handling (SEGV/GPU hang inside
`AppleIntelKBLGraphicsGLDriver`, outside CVL code), with or without sanitizers.
The suite therefore sets `OPENCV_OPENCL_RUNTIME=disabled` via `setenv` at the
top of `main()`, which disables OpenCL process-wide before OpenCV initializes
it. (`cv::ocl::setUseOpenCL(false)` is NOT enough: it only affects the calling
thread, and the subpixel detector runs under `parallel_for_`.)
`detect_leaks=0` silences one-time allocations inside OpenCV/highgui.

## How to strengthen this later

The highest-value additions, roughly in order:

1. Replace the regression sums of `enhance` and `denoising` with small
   hand-verified reference outputs, and give `subpixel "new"` an oracle test.
2. Add a `tests/data/` folder with a real chessboard image + expected corners to
   cover `chessboard::get` and the stereo `pose::*` functions on real data.
3. Fork-based death tests for the `log::error` paths (assert the process exits
   with a non-zero code on invalid input).
