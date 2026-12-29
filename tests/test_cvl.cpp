/*
 * CVL – smoke test suite
 *
 * Self-contained regression tests for the header-only CVL library.
 * Built and run via `make test` from the repository root.
 *
 * Each block exercises one module against known inputs and asserts on the
 * result. Failure prints the line and the failed condition and aborts with a
 * non-zero exit code, so `make test` fails loudly on a regression.
 *
 * NOTE: cvl::log::error() calls abort(), so the intentional-error
 * paths (bad arguments, empty inputs, ...) cannot be exercised in-process and
 * are not covered here.
 */

#include "cvl.hpp"

#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <string>

#include <csignal>
#include <sys/wait.h>
#include <unistd.h>

static int checks = 0;

#define CHECK(cond) do { \
    if(!(cond)) { fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); exit(1); } \
    ++checks; \
  } while(0)

//****************************************************************************/
// helper: true if call() ends in abort(). It runs in a forked process, where
// SIGABRT becomes an exit code (no crash report) and stderr is silenced
//****************************************************************************/
static void onAbort(int) { _exit(42); }

static bool aborts(const std::function<void()> & call) {
  fflush(nullptr);
  pid_t pid = fork();
  if(pid < 0) return false;
  if(pid == 0) {
    signal(SIGABRT, onAbort);
    if(freopen("/dev/null", "w", stderr) == nullptr) _exit(1);
    call();
    _exit(0);
  }
  int status = 0;
  if(waitpid(pid, &status, 0) != pid) return false;
  return WIFEXITED(status) && WEXITSTATUS(status) == 42;
}

//****************************************************************************/
// helper: temp directory for the file-based loaders
//****************************************************************************/
static std::string g_tmpDir;

static std::string tmpPath(const char * name) {
  return g_tmpDir + "/" + name;
}

// fopen that stops the suite instead of returning NULL
static FILE * openFile(const std::string & path, const char * mode) {
  FILE * f = fopen(path.c_str(), mode);
  if(f == nullptr) { fprintf(stderr, "FAIL cannot open %s\n", path.c_str()); exit(1); }
  return f;
}

//****************************************************************************/
// labeling: connectivity 4 vs 8
//****************************************************************************/
static void test_labeling() {
  cv::Mat img = cv::Mat::zeros(10, 10, CV_8UC1);
  img.at<uchar>(2,2) = 255; img.at<uchar>(3,3) = 255; // touching only on the diagonal
  cvl::blobs_t b4, b8;
  cvl::labeling::get(img, cvl::labeling::NEAREST_NEIGHBOURS, 1, b4, img);
  cvl::labeling::get(img, cvl::labeling::NEXT_NEAREST_NEIGHBOURS, 1, b8, img);
  CHECK(b4.size() == 2);   // 4-connectivity keeps them separate
  CHECK(b8.size() == 1);   // 8-connectivity merges them
}

//****************************************************************************/
// blobs_t::finalize: labels follow row-major baricenter order
//****************************************************************************/
static void test_finalize_order() {
  cv::Mat img = cv::Mat::zeros(100, 100, CV_8UC1);
  cv::rectangle(img, cv::Rect(80, 80, 5, 5), cv::Scalar(200), cv::FILLED);
  cv::rectangle(img, cv::Rect(10, 10, 5, 5), cv::Scalar(200), cv::FILLED);
  cv::rectangle(img, cv::Rect(50, 40, 5, 5), cv::Scalar(200), cv::FILLED);
  cvl::blobs_t blobs;
  cvl::labeling::get(img, cvl::labeling::NEXT_NEAREST_NEIGHBOURS, 1, blobs, img);
  CHECK(blobs.size() == 3);
  CHECK(blobs[0].baricenter.y < blobs[1].baricenter.y);
  CHECK(blobs[1].baricenter.y < blobs[2].baricenter.y);
  CHECK(blobs[0].label == 0 && blobs[1].label == 1 && blobs[2].label == 2);
}

//****************************************************************************/
// background: known per-pixel results
//****************************************************************************/
static void test_background() {
  std::vector<cv::Mat> frames;
  int vals[5] = {10, 20, 30, 40, 50};
  for(int v : vals) frames.push_back(cv::Mat(8, 8, CV_8UC1, cv::Scalar(v)));
  cv::Mat dst;
  dst.release(); cvl::background::get(frames, dst, "MEDIAN");    CHECK(dst.at<uchar>(4,4) == 30);
  dst.release(); cvl::background::get(frames, dst, "MODA");      CHECK(dst.at<uchar>(4,4) == 10);
  dst.release(); cvl::background::get(frames, dst, "AVG");       CHECK(dst.at<uchar>(4,4) == 30);
  dst.release(); cvl::background::get(frames, dst, "LIGHTEST");  CHECK(dst.at<uchar>(4,4) == 50);
  dst.release(); cvl::background::get(frames, dst, "DARKEST");   CHECK(dst.at<uchar>(4,4) == 10);
  dst.release(); cvl::background::get(frames, dst, "NONE");      CHECK(dst.at<uchar>(4,4) == 30);
  dst.release(); cvl::background::get(frames, dst, "FIXED", 25); CHECK(dst.at<uchar>(4,4) == 30);

  // regression: DARKEST and AVG with 16 bit images saturated at 255
  std::vector<cv::Mat> frames16;
  for(int v : {1000, 2000, 3000}) frames16.push_back(cv::Mat(8, 8, CV_16UC1, cv::Scalar(v)));
  dst.release(); cvl::background::get(frames16, dst, "LIGHTEST"); CHECK(dst.type() == CV_16UC1 && dst.at<ushort>(4,4) == 3000);
  dst.release(); cvl::background::get(frames16, dst, "DARKEST");  CHECK(dst.type() == CV_16UC1 && dst.at<ushort>(4,4) == 1000);
  dst.release(); cvl::background::get(frames16, dst, "AVG");      CHECK(dst.type() == CV_16UC1 && dst.at<ushort>(4,4) == 2000);

  // regression: AVG with color images used to throw
  std::vector<cv::Mat> framesColor;
  for(int v : {10, 20, 30}) framesColor.push_back(cv::Mat(8, 8, CV_8UC3, cv::Scalar(v, v+1, v+2)));
  dst.release(); cvl::background::get(framesColor, dst, "LIGHTEST"); CHECK(dst.type() == CV_8UC3 && dst.at<cv::Vec3b>(4,4) == cv::Vec3b(30,31,32));
  dst.release(); cvl::background::get(framesColor, dst, "DARKEST");  CHECK(dst.type() == CV_8UC3 && dst.at<cv::Vec3b>(4,4) == cv::Vec3b(10,11,12));
  dst.release(); cvl::background::get(framesColor, dst, "AVG");      CHECK(dst.type() == CV_8UC3 && dst.at<cv::Vec3b>(4,4) == cv::Vec3b(20,21,22));
}

//****************************************************************************/
// threshold: every dispatcher produces a binary image
//****************************************************************************/
static void test_threshold() {
  cv::Mat grad(64, 64, CV_8UC1);
  for(int y=0; y<64; ++y) for(int x=0; x<64; ++x) grad.at<uchar>(y,x) = (uchar)(x*4);
  const char * algos[] = {"GLOBAL", "OTSU", "MEDIAN", "MODA", "PERCENTILE", "ADAPTIVE"};
  double p1[] = {128, 0, 1.0, 1.0, 50, 11};
  for(int a=0; a<6; ++a) {
    cv::Mat src = grad.clone(), out;
    cvl::threshold::get(src, out, algos[a], p1[a], 2, -1);
    double mn, mx; cv::minMaxLoc(out, &mn, &mx);
    CHECK(out.size() == src.size() && out.type() == CV_8UC1);
    CHECK((mn == 0 || mn == 255) && (mx == 0 || mx == 255));
  }
}

//****************************************************************************/
// blobSplitting: split, watershed and fixed modes
//****************************************************************************/
static void test_blobsplitting() {
  auto makeScene = [](cv::Mat & img){
    img = cv::Mat::zeros(20, 40, CV_8UC1);
    cv::rectangle(img, cv::Rect(5, 5, 8, 8),  cv::Scalar(200), cv::FILLED);
    cv::rectangle(img, cv::Rect(25, 5, 8, 8), cv::Scalar(200), cv::FILLED);
    for(int x=13; x<25; ++x) img.at<uchar>(8, x) = 100; // dark bridge
  };
  cv::Mat img; makeScene(img);
  cv::Mat bin; cv::threshold(img, bin, 50, 255, cv::THRESH_BINARY);

  cvl::blobs_t blobs;
  cvl::labeling::get(bin, cvl::labeling::NEXT_NEAREST_NEIGHBOURS, 1, blobs, img);
  CHECK(blobs.size() == 1);   // everything connected through the bridge

  cvl::blobsplitting::get(blobs, img, img, "TO_WHITE", 100, 20, 5, false, false, 0, cvl::labeling::NEXT_NEAREST_NEIGHBOURS);
  CHECK(blobs.size() == 2);

  // watershed refinement path
  cvl::labeling::get(bin, cvl::labeling::NEXT_NEAREST_NEIGHBOURS, 1, blobs, img);
  cvl::blobsplitting::get(blobs, img, img, "TO_WHITE", 100, 20, 5, false, true, 0, cvl::labeling::NEXT_NEAREST_NEIGHBOURS);
  CHECK(blobs.size() == 2);
  CHECK(blobs[0].size() > 0 && blobs[1].size() > 0);

  // Two cores at the ends of a 240x4 bar lie outside the old circle around
  // its center. Check the recovered area on both sides of that circle;
  // watershed can assign a flat plateau to either seed.
  for(bool dark : {false, true}) {
    cv::Mat bar = cv::Mat::zeros(40, 280, CV_8UC1);
    cv::rectangle(bar, cv::Rect(20, 18, 240, 4), cv::Scalar(140), cv::FILLED);
    cv::rectangle(bar, cv::Rect(22, 18, 6, 4), cv::Scalar(245), cv::FILLED);
    cv::rectangle(bar, cv::Rect(252, 18, 6, 4), cv::Scalar(245), cv::FILLED);
    cv::Mat mask = bar > 0;
    if(dark) cv::bitwise_not(bar, bar);
    cvl::labeling::get(mask, cvl::labeling::NEXT_NEAREST_NEIGHBOURS, 1, blobs, bar);
    CHECK(blobs.size() == 1);
    cvl::blobsplitting::get(blobs, bar, bar, dark ? "TO_DARK" : "TO_WHITE",
                             50, 10, 4, false, true, 0, cvl::labeling::NEXT_NEAREST_NEIGHBOURS);
    CHECK(blobs.size() == 2);
    blobs.drawMask(mask);
    CHECK(cv::countNonZero(mask(cv::Rect(60, 18, 10, 4))) > 0);
    CHECK(cv::countNonZero(mask(cv::Rect(210, 18, 10, 4))) > 0);
  }

  // A bounding box would also open up the empty corner of this L to flooding.
  cv::Mat flat(48, 48, CV_8UC1, cv::Scalar(100));
  cv::Mat elbow = cv::Mat::zeros(flat.size(), CV_8UC1);
  cv::rectangle(elbow, cv::Rect(8, 8, 4, 32), cv::Scalar(255), cv::FILLED);
  cv::rectangle(elbow, cv::Rect(8, 36, 32, 4), cv::Scalar(255), cv::FILLED);
  cvl::labeling::get(elbow, cvl::labeling::NEXT_NEAREST_NEIGHBOURS, 1, blobs, flat);
  cvl::blobsplitting::get(blobs, flat, flat, "TO_DARK", 500, 10, 4, false, true, 0,
                           cvl::labeling::NEXT_NEAREST_NEIGHBOURS);
  CHECK(blobs.size() == 1);
  cv::Mat refined(flat.size(), CV_8UC1);
  blobs.drawMask(refined);
  CHECK(cv::countNonZero(refined(cv::Rect(13, 8, 27, 27))) == 0);

  // FIXED mode
  cvl::labeling::get(bin, cvl::labeling::NEXT_NEAREST_NEIGHBOURS, 1, blobs, img);
  cvl::blobsplitting::get(blobs, img, img, "TO_WHITE", 100, 20, 5, false, false, 0, cvl::labeling::NEXT_NEAREST_NEIGHBOURS);
  cvl::blobsplitting::get(blobs, img, img, "FIXED", 0, 20, 5, false, false, 4, cvl::labeling::NEXT_NEAREST_NEIGHBOURS);
  CHECK(blobs.size() == 2);
}

//****************************************************************************/
// clustering: two well-separated groups
//****************************************************************************/
static void test_clustering() {
  cvl::blobs_t blobs;
  int pos[4][2] = {{0,0},{1,1},{50,50},{51,51}};
  for(auto & p : pos) { cvl::blob_t b; b.add(p[0], p[1], 100); blobs.add(b); }
  blobs.finalize();
  std::vector<cvl::blobs_t> clusters;
  cvl::clustering::NN(blobs, clusters, 2.0);
  CHECK(clusters.size() == 2);
  CHECK(clusters[0].size() == 2 && clusters[1].size() == 2);
}

//****************************************************************************/
// clustering: the grid overloads for 2D points must give exactly the clusters
// of the generic brute-force version (same clusters, same order)
//****************************************************************************/
static void test_clustering_grid() {
  using namespace cvl::utils;
  cv::RNG rng(3);
  for(int kind=0; kind<6; ++kind) {
    std::vector<cv::Point2d> pts;
    for(int i=0; i<200; ++i) {
      switch(kind) {
        case 0:  pts.push_back(cv::Point2d(rng.uniform(0., 1000.), rng.uniform(0., 1000.))); break;
        case 1:  pts.push_back(cv::Point2d(rng.uniform(0, 20), rng.uniform(0, 20))); break;    // duplicates, equal distances
        case 2:  pts.push_back(cv::Point2d(rng.uniform(0., 1000.), 5)); break;                 // collinear
        case 3:  pts.push_back(cv::Point2d(7, 7)); break;                                      // all coincident
        case 4:  pts.push_back(cv::Point2d(rng.gaussian(3) + (i%5)*200, rng.gaussian(3) + (i%3)*150)); break;
        default: pts.push_back(cv::Point2d(i%17, std::floor(i/17.0))); break;                                // lattice
      }
    }
    double brute = medianFirstNNDistance(pts, defaultDistanceOp);
    CHECK(medianFirstNNDistance(pts) == brute);
    for(double factor : {0.0, 1.0, 1.5, 50.0, -1.0, (double)INFINITY}) {
      std::vector<std::vector<size_t>> a, b;
      connectedComponents(pts, brute*factor, a, 2, defaultDistanceOp);
      connectedComponents(pts, brute*factor, b, 2);
      CHECK(a == b);
    }
  }
  // degenerate sets
  std::vector<cv::Point2d> none, one(1, cv::Point2d(3, 4));
  std::vector<std::vector<size_t>> clusters;
  connectedComponents(none, 1.0, clusters);
  CHECK(clusters.empty());
  CHECK(medianFirstNNDistance(one) == FLT_MAX);
  connectedComponentsMedianFirstNN(one, clusters);
  CHECK(clusters.size() == 1 && clusters[0].size() == 1 && clusters[0][0] == 0);
}

//****************************************************************************/
// labeling: order of the pixels, merge of two arms, minimum mass, offset
//****************************************************************************/
static void test_labeling_details() {
  // a "U" (two arms joined by the last row) and a single pixel
  cv::Mat bin = cv::Mat::zeros(6, 8, CV_8UC1);
  for(int y=1; y<=4; ++y) { bin.at<uchar>(y,1) = 255; bin.at<uchar>(y,3) = 255; }
  bin.at<uchar>(4,2) = 255;
  bin.at<uchar>(2,6) = 255;
  cv::Mat gray(6, 8, CV_8UC1);
  for(int y=0; y<6; ++y) for(int x=0; x<8; ++x) gray.at<uchar>(y,x) = (uchar)(10*y + x);
  cvl::blobs_t blobs;
  cvl::labeling::get(bin, cvl::labeling::NEAREST_NEIGHBOURS, 1, blobs, gray);
  CHECK(blobs.size() == 2);
  size_t u = (blobs[0].size() == 9) ? 0 : 1;
  CHECK(blobs[u].size() == 9 && blobs[1-u].size() == 1);
  // the pixels of a blob are listed row by row, with the intensity of the original
  bool ordered = true, intensity = true;
  for(size_t i=0; i<blobs[u].pixels.size(); ++i) {
    const cv::Point3i & p = blobs[u].pixels[i];
    if(i > 0) { const cv::Point3i & q = blobs[u].pixels[i-1]; if(!(q.y < p.y || (q.y == p.y && q.x < p.x))) ordered = false; }
    if(p.z != 10*p.y + p.x) intensity = false;
  }
  CHECK(ordered && intensity);
  CHECK(blobs[u].pixels[0] == cv::Point3i(1, 1, 11) && blobs[u].pixels[8] == cv::Point3i(3, 4, 43));
  // minimum mass: the single pixel is dropped; with 0 no empty blob is returned
  cvl::labeling::get(bin, cvl::labeling::NEAREST_NEIGHBOURS, 2, blobs, gray);
  CHECK(blobs.size() == 1 && blobs[0].size() == 9);
  cvl::labeling::get(bin, cvl::labeling::NEAREST_NEIGHBOURS, 0, blobs, gray);
  CHECK(blobs.size() == 2 && blobs[0].size() > 0 && blobs[1].size() > 0);
  // nothing to label
  cvl::labeling::get(cv::Mat::zeros(6, 8, CV_8UC1), cvl::labeling::NEXT_NEAREST_NEIGHBOURS, 1, blobs, gray);
  CHECK(blobs.size() == 0);
  // offset: the mask is a crop of the original
  cvl::labeling::get(bin(cv::Rect(5, 1, 3, 3)), cvl::labeling::NEAREST_NEIGHBOURS, 1, blobs, gray, cv::Point(5, 1));
  CHECK(blobs.size() == 1 && blobs[0].pixels[0] == cv::Point3i(6, 2, 26));
}

//****************************************************************************/
// convert: 16 -> 8 modes
//****************************************************************************/
static void test_convert() {
  cv::Mat s16(4, 4, CV_16UC1);
  for(int i=0; i<16; ++i) s16.at<ushort>(i/4, i%4) = (ushort)(1000 + i*100);
  cv::Mat d8;
  cvl::convert::from16to8(s16, d8, cvl::convert::LINEAR_MINMAX);
  double mn, mx; cv::minMaxLoc(d8, &mn, &mx);
  CHECK(mn == 0 && mx == 255);
  cvl::convert::from16to8(s16, d8, cvl::convert::LINEAR);
  cvl::convert::from16to8(s16, d8, cvl::convert::LINEAR_CUTWINGS, 0.1);
  cvl::convert::from16to8(s16, d8, cvl::convert::LINEAR_CUTEXTREMAL);
  auto ab = cvl::convert::from16to8(s16, d8, cvl::convert::UPPER);
  CHECK(std::isinf(ab.first));
  cvl::convert::from16to8(s16, d8, cvl::convert::LOWER);
  // UPPER / LOWER sono il byte alto / basso esatto (0x01FF = 511 -> 1 e 255, senza arrotondare)
  cv::Mat one(1, 1, CV_16UC1, cv::Scalar(0x01FF));
  cvl::convert::from16to8(one, d8, cvl::convert::UPPER);
  CHECK(d8.type() == CV_8UC1 && d8.at<uchar>(0,0) == 1);
  cvl::convert::from16to8(one, d8, cvl::convert::LOWER);
  CHECK(d8.type() == CV_8UC1 && d8.at<uchar>(0,0) == 255);
}

//****************************************************************************/
// contours: internal vs external pixel counts on a 3x3 square
//****************************************************************************/
static void test_contours() {
  cv::Mat img = cv::Mat::zeros(5, 5, CV_8UC1);
  cv::rectangle(img, cv::Rect(1, 1, 3, 3), cv::Scalar(255), cv::FILLED);
  std::vector<cv::Point> ci, ce;
  cvl::contours::get(img, cvl::contours::INTERNAL, ci);
  cvl::contours::get(img, cvl::contours::EXTERNAL, ce);
  CHECK(ci.size() == 8);   // border pixels of the filled square
  CHECK(ce.size() == 12);  // background ring around it

  // regression: the outside of the image is background for the internal contour
  cv::Mat full(6, 6, CV_8UC1, cv::Scalar(255));
  cvl::contours::get(full, cvl::contours::INTERNAL, ci);
  cvl::contours::get(full, cvl::contours::EXTERNAL, ce);
  CHECK(ci.size() == 20 && ce.empty());

  cv::Mat corner = cv::Mat::zeros(8, 8, CV_8UC1);
  corner(cv::Rect(0, 0, 6, 6)).setTo(255);
  cvl::contours::get(corner, cvl::contours::INTERNAL, ci);
  CHECK(ci.size() == 20);
}

//****************************************************************************/
// baricenter: +0.5 pixel-center convention
//****************************************************************************/
static void test_baricenter() {
  std::vector<cv::Point3i> px = { {5, 7, 100} };
  cv::Point2d g = cvl::baricenter::get(px, "GEOMETRIC");
  CHECK(g.x == 5.5 && g.y == 7.5);
  cv::Point2d m = cvl::baricenter::get(px, "MAX_INTENSITY");
  CHECK(m.x == 5.5 && m.y == 7.5);
}

//****************************************************************************/
// subpixel: refine a synthetic checkerboard saddle
//****************************************************************************/
static void test_subpixel() {
  cv::Mat cb(64, 64, CV_8UC1);
  for(int y=0; y<64; ++y) for(int x=0; x<64; ++x)
    cb.at<uchar>(y,x) = ((x < 32) ^ (y < 32)) ? 200 : 50;
  cv::GaussianBlur(cb, cb, cv::Size(5,5), 0);
  std::vector<cv::Point2f> corners = { {30.5f, 30.5f} };
  cvl::subpixel::get(cb, corners, 15, "old");
  CHECK(std::fabs(corners[0].x - 31.5f) < 1.0f);
  CHECK(std::fabs(corners[0].y - 31.5f) < 1.0f);
  std::vector<cv::Point2f> corners2 = { {30.5f, 30.5f} };
  cvl::subpixel::get(cb, corners2, 40, "new"); // must not crash
  CHECK(corners2.size() == 1);
}

//****************************************************************************/
// deflickering: constant frames come out as the temporal mean of their window
//****************************************************************************/
static void test_deflickering() {
  std::vector<cv::Mat> frames;
  int vals[5] = {100, 110, 90, 105, 95};
  for(int v : vals) frames.push_back(cv::Mat(16, 16, CV_8UC1, cv::Scalar(v)));
  // on a constant frame the local mean equals the frame, so both modes give
  // the mean of the 3-frame window (shifted inside the sequence at the ends)
  int expected[5] = {100, 100, 102, 97, 97};
  auto allEqual = [&expected](const std::vector<cv::Mat> & out) {
    for(int j=0; j<5; ++j) {
      double mn, mx; cv::minMaxLoc(out[(size_t)j], &mn, &mx);
      if(mn != expected[j] || mx != expected[j]) return false;
    }
    return true;
  };
  cvl::deflickering_t additive;
  additive.init(3, 3);
  std::vector<cv::Mat> means, out;
  for(auto & f : frames) means.push_back(additive.getLocalMean(f));
  additive.deflicker(frames, means, out);
  CHECK(out.size() == 5 && allEqual(out));
  cvl::deflickering_t multiplicative;
  multiplicative.init(3, 3, "MULTIPLICATIVE");
  multiplicative.deflicker(frames, means, out);
  CHECK(allEqual(out));
  // the output vector may be the input one
  additive.deflicker(frames, means, frames);
  CHECK(allEqual(frames));
}

//****************************************************************************/
// loader / corners_t / chessboard_t: round-trip through text files
//****************************************************************************/
static void test_loaders() {
  {
    FILE * f = openFile(tmpPath("loader.txt"), "w");
    fprintf(f, "1 2 3\n# comment\n4 5 6\n");
    fclose(f);
    std::vector<std::pair<int,int>> rows;
    cvl::loader_t ld;
    ld(tmpPath("loader.txt"), "1 3", [&rows](const cvl::loader_t::data_t & d){ rows.push_back({ d.get<int>(0), d.get<int>(1) }); });
    CHECK(rows.size() == 2);
    CHECK(rows[0].first == 1 && rows[0].second == 3);
    CHECK(rows[1].first == 4 && rows[1].second == 6);
  }
  {
    FILE * f = openFile(tmpPath("corners.txt"), "w");
    fprintf(f, "id 0 z 1.5 2.5\nid 1 z 3.5 4.5\n");
    fclose(f);
    cvl::corners_t crn;
    crn.load(tmpPath("corners.txt"));
    CHECK(crn.size() == 2);
    CHECK(crn[0][0] == cv::Point2d(1.5, 2.5));
    CHECK(crn[1][0] == cv::Point2d(3.5, 4.5));
  }
  {
    FILE * f = openFile(tmpPath("chess.txt"), "w");
    fprintf(f, "f1 0 0 0 10.0 20.0\nf1 1 0 0 30.0 40.0\nf2 0 0 0 50.0 60.0\n");
    fclose(f);
    cvl::chessboard_t cbt;
    cbt.load(tmpPath("chess.txt"));
    CHECK(cbt.objectPoints.size() == 2);
    CHECK(cbt.imagePoints[0].size() == 2 && cbt.imagePoints[1].size() == 1);
    CHECK(cbt.imagePoints[1][0] == cv::Point2d(50.0, 60.0));
  }
}

//****************************************************************************/
// colors / hex
//****************************************************************************/
static void test_colors() {
  CHECK(cvl::colors::RGBtoHex(255, 0, 0) == "#FF0000");
  CHECK(cvl::utils::decToHex(0) == "00");
  CHECK(cvl::utils::decToHex(255) == "FF");
  CHECK(cvl::colors::get("red") == cv::Vec3b(0, 0, 255));
  // regression (FIX-002): getRGBHex deve produrre #RRGGBB dalla palette BGR
  // (prima della correzione "red" usciva #0000FF, con R e B scambiati)
  CHECK(cvl::colors::getRGBHex("red") == "#FF0000");
  CHECK(cvl::colors::getRGBHex("blue") == "#0000FF");
  CHECK(cvl::colors::BGRtoHex(cvl::colors::get("red")) == "#FF0000");
}

//****************************************************************************/
// io helpers
//****************************************************************************/
static void test_io() {
  CHECK(cvl::io::basename("/a/b/c.png") == "c.png");
  CHECK(cvl::io::subdirName("/a/b/c.png") == "b");
  CHECK(cvl::io::isToSkip("   # x") == true);
  CHECK(cvl::io::isToSkip("data") == false);
  // regression (FIX-003): directory come primo componente di un path relativo
  // (prima della correzione "a/b.png" restituiva "")
  CHECK(cvl::io::subdirName("a/b.png") == "a");
  CHECK(cvl::io::subdirName("/x/a/b.png") == "a");
  CHECK(cvl::io::subdirName("c.png") == "");
  CHECK(cvl::io::subdirName("/c.png") == "");
  // expandPath (FIX-013): normalizza // e /./ e il file resta raggiungibile
  std::string messy = g_tmpDir + "//./expand.txt";
  FILE * f = openFile((g_tmpDir + "/expand.txt"), "w");
  fprintf(f, "x\n");
  fclose(f);
  cvl::io::expandPath(messy);
  CHECK(messy.find("//") == std::string::npos);
  CHECK(messy.find("/./") == std::string::npos);
  FILE * g = fopen(messy.c_str(), "r");
  CHECK(g != nullptr);
  fclose(g);
}

//****************************************************************************/
// opencv helpers and drawing
//****************************************************************************/
static void test_opencv_helpers() {
  cv::Rect r1(0, 0, 4, 4), r2(2, 2, 6, 6);
  CHECK(cvl::minEnclosureRoi(r1, r2) == (r1 | r2));

  cv::Point p1(0, 0), p2(10, 0);
  cvl::shrinkLine(p1, p2, 2);
  CHECK(p1 == cv::Point(2, 0) && p2 == cv::Point(8, 0));

  // scaleLine: midpoint computed in double (center 2.5, not rounded to 2)
  cv::Point q1(1, 0), q2(4, 0);
  cvl::scaleLine(q1, q2, 2.0);
  CHECK(q2.x == 5);

  std::vector<cv::Point> tp = { {0,0}, {5,0}, {3,2} };
  CHECK(cvl::getTopRightPoint(tp) == cv::Point(5, 0));

  CHECK(cvl::utils::median(std::vector<double>{3, 1, 2}) == 2.0);
  CHECK(cvl::utils::median(std::vector<double>{4, 1, 3, 2}) == 2.5);

  cv::Mat canvas(100, 100, CV_8UC3, cv::Scalar::all(0));
  cvl::drawString(canvas, "123", cv::Point(10, 10), cvl::yellow);
  cvl::drawNumber(canvas, 42, cv::Point(10, 30), cvl::red);
  cvl::drawParabola(canvas, cv::Vec3d(0.01, -1, 50), cvl::lime);
  cvl::drawParabola(canvas, cv::Vec3d(1e8, 1e8, 1e8), cvl::lime); // huge y: must not UB/crash
  cvl::drawRotatedText(canvas, "test", cv::Point(50, 50), 30, 0.4, cv::Scalar(0, 255, 0));
  cvl::drawDistanceMarker(canvas, cv::Point(10, 90), cv::Point(90, 90), "8 cm", cv::Scalar(255, 0, 0));
  cvl::draw::dashedCircle(canvas, cv::Point(50, 50), 20, 5, 5, cv::Scalar(0, 0, 255));
  cvl::draw::cross(canvas, cv::Point2f(50, 50), 3, cv::Scalar(255, 255, 0));

  cv::Mat c1(8, 8, CV_8UC1, cv::Scalar(7));
  cv::Mat h;
  cvl::histogram8bit(c1, h);
  CHECK(h.at<float>(7) == 64.0f);
  cv::Mat s16(4, 4, CV_16UC1, cv::Scalar(500));
  s16.at<ushort>(0,0) = 100;
  int mn, mx;
  cvl::histogram16bit(s16, h, mn, mx);
  CHECK(mn == 100 && mx == 500);
}

//****************************************************************************/
// enhance dispatchers (single-channel, must not throw)
//****************************************************************************/
static void test_enhance() {
  cv::Mat r(64, 64, CV_8UC1);
  cv::randu(r, 0, 255);
  cv::Mat t;
  t = r.clone(); cvl::enhance::get(t, "LAPLACIAN", 1.1);
  t = r.clone(); cvl::enhance::get(t, "UNSHARPMASK", 4, 1, 5, 3); // even size must not throw
  t = r.clone(); cvl::enhance::get(t, "CONTRAST", 1.2, 10);
  t = r.clone(); cvl::enhance::get(t, "AUTO_CONTRAST", 1);
  t = r.clone(); cvl::enhance::get(t, "EQUALIZE_HISTOGRAM", 0);
  // gamma: Levels-midtone convention, 255*(v/255)^(1/gamma)
  cv::Mat g(1, 3, CV_8UC1);
  g.at<uchar>(0) = 0; g.at<uchar>(1) = 64; g.at<uchar>(2) = 255;
  cvl::enhance::get(g, "GAMMA", 2.0);
  CHECK(g.at<uchar>(0) == 0 && g.at<uchar>(1) == 128 && g.at<uchar>(2) == 255);
  // an empty grid is refused (OpenCV would divide by zero)
  CHECK(aborts([&r]() { cv::Mat m = r.clone(); cvl::enhance::clahe(m, 2, cv::Size(0, 8)); }));
  CHECK(aborts([&r]() { cv::Mat m = r.clone(); cvl::enhance::clahe(m, 2, cv::Size(8, 0)); }));
  t = r.clone(); cvl::enhance::get(t, "CLAHE", 2, 8, 8);
  CHECK(t.size() == r.size() && t.type() == CV_8UC1);
}

//****************************************************************************/
// denoising dispatchers
//****************************************************************************/
static void test_denoising() {
  cv::Mat r(64, 64, CV_8UC1);
  cv::randu(r, 0, 255);
  cv::Mat t;
  t = r.clone(); cvl::denoising::get(t, "GAUSSIAN", 3);
  t = r.clone(); cvl::denoising::get(t, "MEDIAN", 3);
  t = r.clone(); cvl::denoising::get(t, "MORPHOLOGY", 3);
  t = r.clone(); cvl::denoising::get(t, "LOWLIGHTFILTER", 1.5);
  t = r.clone(); cvl::denoising::get(t, "STARFLAG", 3, 2);
  CHECK(t.size() == r.size() && t.type() == CV_8UC1);
}

//****************************************************************************/
// blob draw round-trip: drawn mask has exactly `size()` pixels set
//****************************************************************************/
static void test_blob_draw() {
  cv::Mat img = cv::Mat::zeros(10, 10, CV_8UC1);
  cv::rectangle(img, cv::Rect(2, 3, 4, 3), cv::Scalar(200), cv::FILLED);
  cvl::blobs_t blobs;
  cvl::labeling::get(img, cvl::labeling::NEXT_NEAREST_NEIGHBOURS, 1, blobs, img);
  CHECK(blobs.size() == 1);
  const cvl::blob_t & b = blobs[0];
  cv::Mat roiImg = cv::Mat::zeros(b.getImageSize(), CV_8UC1);
  b.drawMask(roiImg, cv::Point(b.roi.x, b.roi.y));
  CHECK((size_t)cv::countNonZero(roiImg) == b.size());

  std::vector<cv::Point2f> bc;
  blobs.getBaricenters(bc); // renamed API
  CHECK(bc.size() == 1);

  // blobs_t::save: the last column is the blob MAX (default), MIN or MEAN intensity
  cv::Mat two = cv::Mat::zeros(10, 10, CV_8UC1);
  two.at<uchar>(2,2) = 10; two.at<uchar>(2,3) = 30;
  cvl::labeling::get(two, cvl::labeling::NEXT_NEAREST_NEIGHBOURS, 1, blobs, two);
  auto savedLine = [&blobs](const char * mode, bool area = false) {
    FILE * f = openFile(tmpPath("save.txt"), "w");
    if(mode == nullptr) blobs.save(f, 1, 7);
    else                blobs.save(f, 1, 7, NULL, mode, area);
    fclose(f);
    char line[256] = "";
    f = openFile(tmpPath("save.txt"), "r");
    if(fgets(line, sizeof(line), f) == nullptr) line[0] = '\0';
    fclose(f);
    return std::string(line);
  };
  CHECK(savedLine(nullptr) == "1 0007 0000 3.0000 2.5000 30.0\n");
  CHECK(savedLine("MAX")   == "1 0007 0000 3.0000 2.5000 30.0\n");
  CHECK(savedLine("MIN")   == "1 0007 0000 3.0000 2.5000 10.0\n");
  CHECK(savedLine("MEAN")  == "1 0007 0000 3.0000 2.5000 20.0\n");
  // two intensity columns (mean, then peak) and the optional area column
  CHECK(savedLine("MEAN_MAX")       == "1 0007 0000 3.0000 2.5000 20.0 30.0\n");
  CHECK(savedLine("MEAN_MIN")       == "1 0007 0000 3.0000 2.5000 20.0 10.0\n");
  CHECK(savedLine("MAX", true)      == "1 0007 0000 3.0000 2.5000 30.0 2\n");
  CHECK(savedLine("MEAN_MAX", true) == "1 0007 0000 3.0000 2.5000 20.0 30.0 2\n");
}

//****************************************************************************/
// VALUE REGRESSION
//
// The blocks below check the numeric results of the library on a synthetic
// scene, not just that the calls do not crash. The expected values were
// obtained with OpenCV 5.1: integer-exact operations are compared
// exactly, the ones that go through floating point filters (blur, resize,
// CLAHE, ...) with a small tolerance, so that a different SIMD path does not
// break the suite while a real change of behaviour still does.
//****************************************************************************/

// deterministic scene: horizontal ramp + noise, three bright blobs (two of
// them touching) and a dark one
static cv::Mat makeScene() {
  cv::Mat img(96, 128, CV_8UC1);
  uint32_t seed = 12345;
  for(int y=0; y<img.rows; ++y) for(int x=0; x<img.cols; ++x) {
    seed = seed * 1664525u + 1013904223u;
    img.at<uchar>(y,x) = (uchar)(20 + x/2 + (int)((seed >> 24) % 17));
  }
  cv::circle(img, cv::Point(30,30), 9, cv::Scalar(220), cv::FILLED);
  cv::circle(img, cv::Point(44,32), 7, cv::Scalar(200), cv::FILLED);
  cv::rectangle(img, cv::Rect(80,50,14,10), cv::Scalar(240), cv::FILLED);
  cv::circle(img, cv::Point(100,20), 5, cv::Scalar(5), cv::FILLED);
  return img;
}

static double sumOf(const cv::Mat & m) { cv::Scalar s = cv::sum(m); return s[0] + s[1] + s[2] + s[3]; }

// relative comparison for the results of floating point filters
static bool near(double value, double expected, double relTol = 0.002) {
  return std::fabs(value - expected) <= relTol * std::fabs(expected);
}

//****************************************************************************/
// values: threshold
//****************************************************************************/
static void test_values_threshold() {
  const cv::Mat img = makeScene();
  CHECK(sumOf(img) == 813572);
  cv::Mat mask = cv::Mat::zeros(img.size(), CV_8UC1);
  mask(cv::Rect(10,10,90,70)) = 255;

  // statistics used by the dispatchers
  CHECK(cvl::threshold::utils::otsu(img, -1) == 99);
  CHECK(cvl::threshold::utils::otsu(img, 240) == 99);
  CHECK(cvl::threshold::utils::moda(img) == 220);
  CHECK(cvl::threshold::utils::median(img) == 61);
  CHECK(cvl::threshold::utils::percentile(img, 90) == 89);
  CHECK(cvl::threshold::utils::moda(img, mask, 240) == 220);
  CHECK(cvl::threshold::utils::median(img, mask, 240) == 57);

  struct { const char * algo; double p1; double thr; double sum; double thrMask; double sumMask; } cases[] = {
    { "GLOBAL",     128, 128,  136170, 128,  136170 },
    { "OTSU",         0, 100,  136170,  86,  136170 },
    { "MEDIAN",     1.2,  73, 1027650,  69,  424830 },
    { "MODA",       1.3, 286,       0, 286,       0 },
    { "PERCENTILE",  80,  81,  651780,  72,  328950 },
  };
  for(auto & c : cases) {
    cv::Mat src = img.clone(), out;
    CHECK(cvl::threshold::get(src, out, c.algo, c.p1, 2, -1) == c.thr);
    CHECK(sumOf(out) == c.sum);
    src = img.clone();
    CHECK(cvl::threshold::get(src, out, c.algo, c.p1, 2, 30, mask) == c.thrMask);
    CHECK(sumOf(out) == c.sumMask);
  }
  cv::Mat src = img.clone(), out;
  cvl::threshold::get(src, out, "ADAPTIVE", 11, 2, -1);
  CHECK(sumOf(out) == 1769955);
}

//****************************************************************************/
// threshold: Otsu on a mask and Otsu ignoring one value
//****************************************************************************/
static void test_threshold_otsu_mask() {
  // left half: 50 and 200; right half: 10 and 20. The Otsu threshold of the
  // whole image separates the halves, the one of the right half 10 from 20
  cv::Mat img(20, 40, CV_8UC1);
  for(int y=0; y<20; ++y) for(int x=0; x<40; ++x)
    img.at<uchar>(y,x) = (uchar)(x < 20 ? (y < 10 ? 50 : 200) : (y < 10 ? 10 : 20));
  cv::Mat right = cv::Mat::zeros(img.size(), CV_8UC1);
  right(cv::Rect(20, 0, 20, 20)) = 255;
  cv::Mat none = cv::Mat::zeros(img.size(), CV_8UC1);
  int whole = cvl::threshold::utils::otsu(img, cv::Mat());
  CHECK(whole >= 50 && whole < 200);
  CHECK(whole == (int)cv::threshold(img, none.clone(), 0, 255, cv::THRESH_BINARY | cv::THRESH_OTSU));
  int masked = cvl::threshold::utils::otsu(img, right);
  CHECK(masked >= 10 && masked < 20);
  CHECK(cvl::threshold::utils::otsu(img, none) == 0);
  // the dispatcher: only the 20s of the right half survive, also in place
  cv::Mat src = img.clone(), out;
  CHECK(cvl::threshold::otsu(src, out, right) == masked + 1);
  CHECK(cv::countNonZero(out) == 200 && cv::countNonZero(out(cv::Rect(20, 10, 20, 10))) == 200);
  src = img.clone();
  cvl::threshold::otsu(src, src, right);
  CHECK(cv::norm(src, out, cv::NORM_INF) == 0);
  // ignoring one value: without the 200s the threshold falls among 10, 20 and 50
  int noBright = cvl::threshold::utils::otsu(img, 200);
  CHECK(noBright >= 10 && noBright < 50);
  CHECK(cvl::threshold::utils::otsu(img, 999) == whole);
}

//****************************************************************************/
// values: enhance
//****************************************************************************/
static void test_values_enhance() {
  const cv::Mat img = makeScene();
  struct { const char * algo; double p1, p2, p3, p4; double sum; } cases[] = {
    { "LAPLACIAN",          1.1, 1, 5, 1,  694526 },
    { "UNSHARPMASK",          5, 1, 5, 3,  813667 },
    { "CONTRAST",           1.2, 10, 5, 1, 1088431 },
    { "GAMMA",              2.0, 1, 5, 1, 1548131 },
    { "AUTO_CONTRAST",        1, 1, 5, 1,  819234 },
    { "EQUALIZE_HISTOGRAM",   0, 1, 5, 1, 1578053 },
    { "CLAHE",                2, 8, 8, 1, 1265678 },
  };
  for(auto & c : cases) {
    cv::Mat t = img.clone();
    cvl::enhance::get(t, c.algo, c.p1, c.p2, c.p3, c.p4);
    CHECK(t.size() == img.size() && t.type() == CV_8UC1);
    CHECK(near(sumOf(t), c.sum));
  }
  // auto_alpha_beta walks a 1D histogram: 8 bit (256 bins) and 16 bit (65536 bins)
  float alpha, beta;
  cvl::enhance::utils::auto_alpha_beta(img, 1, alpha, beta);
  CHECK(near(alpha, 1.08974361, 1e-5) && near(beta, -5.44871807, 1e-5));
  cv::Mat img16; img.convertTo(img16, CV_16U, 200);
  cvl::enhance::utils::auto_alpha_beta(img16, 1, alpha, beta);
  CHECK(near(alpha, 1.39439142, 1e-5) && near(beta, -1394.39136, 1e-5));
}

//****************************************************************************/
// values: denoising
//****************************************************************************/
static void test_values_denoising() {
  const cv::Mat img = makeScene();
  cv::Mat t;
  // rank / morphological filters: exact
  t = img.clone(); cvl::denoising::get(t, "MEDIAN", 5, 2);     CHECK(sumOf(t) == 808795);
  t = img.clone(); cvl::denoising::get(t, "MORPHOLOGY", 5, 2); CHECK(sumOf(t) == 738305);
  t = img.clone(); cvl::denoising::get(t, "STARFLAG", 3, 2);   CHECK(sumOf(t) == 813221);
  t = img.clone(); cvl::denoising::get(t, "LOWLIGHTFILTER", 1.5, 2); CHECK(sumOf(t) == 156376);
  // floating point filters
  t = img.clone(); cvl::denoising::get(t, "GAUSSIAN", 5, 2);   CHECK(near(sumOf(t), 813599));
  t = img.clone(); cvl::denoising::blur(t, 5);                 CHECK(near(sumOf(t), 813525));
  // regression: bilateralFilter() used to call cv::bilateralFilter in-place, which always throws
  t = img.clone(); cvl::denoising::bilateralFilter(t);         CHECK(near(sumOf(t), 813495));
  CHECK(t.size() == img.size() && t.type() == CV_8UC1);
  t = img.clone(); CHECK(cvl::denoising::utils::median(t) == 61);
}

//****************************************************************************/
// values: convert and histograms
//****************************************************************************/
static void test_values_convert() {
  const cv::Mat img = makeScene();
  cv::Mat s16(img.size(), CV_16UC1);
  for(int y=0; y<img.rows; ++y) for(int x=0; x<img.cols; ++x)
    s16.at<ushort>(y,x) = (ushort)(500 + img.at<uchar>(y,x) * 37 + ((x*y) % 11));
  CHECK(sumOf(s16) == 36301653);

  // regression (OpenCV 5): cv::calcHist returns a 1xN Mat for a 1D histogram
  // (it was Nx1), so the bins must be walked with total(), not with rows
  cv::Mat h; int mn, mx;
  cvl::histogram16bit(s16, h, mn, mx);
  CHECK(h.total() == 65536 && sumOf(h) == 12288);
  CHECK(mn == 685 && mx == 9390);
  cvl::histogram8bit(img, h);
  CHECK(h.total() == 256 && sumOf(h) == 12288 && h.at<float>(240) == 140);
  cvl::histogram8bit(img, h, 240);
  CHECK(sumOf(h) == 12148 && h.at<float>(240) == 0);
  cv::Mat mask = cv::Mat::zeros(img.size(), CV_8UC1);
  mask(cv::Rect(10,10,90,70)) = 255;
  cvl::histogram8bit(img, h, mask, 240);
  CHECK(sumOf(h) == 6160);

  cv::Mat d8;
  struct { int mode; double value; double alpha, beta; double sum; } cases[] = {
    { cvl::convert::LINEAR,             0,    0.00389105058,   0.0,          141130 },
    { cvl::convert::LINEAR_MINMAX,      0,    0.0292935095,  -20.066054,     816782 },
    { cvl::convert::LINEAR_CUTWINGS,    0.05, 0.102615694,  -161.619718,    1502113 },
    { cvl::convert::LINEAR_CUTEXTREMAL, 3,    0.0293002413,  -20.0999655,    816620 },
  };
  for(auto & c : cases) {
    auto ab = cvl::convert::from16to8(s16, d8, c.mode, c.value);
    CHECK(near(ab.first, c.alpha, 1e-6));
    CHECK(std::fabs(ab.second - c.beta) < 1e-4);
    CHECK(d8.type() == CV_8UC1 && near(sumOf(d8), c.sum, 0.0005));
  }
  // LINEAR_MINMAX must use the whole 8 bit range
  cvl::convert::from16to8(s16, d8, cvl::convert::LINEAR_MINMAX);
  double lo, hi; cv::minMaxLoc(d8, &lo, &hi);
  CHECK(lo == 0 && hi == 255);
  // UPPER / LOWER are the exact high / low byte
  cvl::convert::from16to8(s16, d8, cvl::convert::UPPER); CHECK(sumOf(d8) == 135566);
  cvl::convert::from16to8(s16, d8, cvl::convert::LOWER); CHECK(sumOf(d8) == 1596757);
  cvl::convert::from16to8(s16, d8, 0.02, -3.0);          CHECK(near(sumOf(d8), 689198, 0.0005));
}

//****************************************************************************/
// values: background and deflickering on frames that really differ
//****************************************************************************/
static void test_values_background() {
  const cv::Mat img = makeScene();
  std::vector<cv::Mat> frames;
  for(int k=0; k<7; ++k) {
    cv::Mat f = img.clone();
    f += cv::Scalar((k * 37) % 23);
    cv::circle(f, cv::Point(20 + k*12, 70), 6, cv::Scalar(250 - k*20), cv::FILLED);
    frames.push_back(f);
  }
  struct { const char * algo; double sum; } cases[] = {
    { "MEDIAN", 938259 }, { "MODA", 815785 }, { "LIGHTEST", 1137097 }, { "DARKEST", 813685 },
    { "NONE", 1059497 }, { "FIXED", 1057553 },
  };
  for(auto & c : cases) {
    cv::Mat dst;
    cvl::background::get(frames, dst, c.algo, 25);
    CHECK(dst.size() == img.size() && dst.type() == CV_8UC1);
    CHECK(sumOf(dst) == c.sum);
  }
  cv::Mat dst;
  cvl::background::get(frames, dst, "AVG");
  CHECK(near(sumOf(dst), 938435, 0.0005));
  dst.release();
  cvl::background::bucket(frames, dst);
  CHECK(sumOf(dst) == 48422);

  cvl::deflickering_t additive;
  additive.init(3, 5);
  std::vector<cv::Mat> means, out;
  for(auto & f : frames) means.push_back(additive.getLocalMean(f));
  CHECK(means[0].type() == CV_32FC1 && near(sumOf(means[0]), 837516));
  additive.deflicker(frames, means, out);
  CHECK(near(sumOf(out[0]), 908121) && near(sumOf(out[3]), 962725) && near(sumOf(out[6]), 932308));
  cvl::deflickering_t multiplicative;
  multiplicative.init(3, 5, "MULTIPLICATIVE");
  multiplicative.deflicker(frames, means, out);
  CHECK(near(sumOf(out[0]), 910392) && near(sumOf(out[3]), 966637) && near(sumOf(out[6]), 928484));
}

//****************************************************************************/
// values: labeling, contours, baricenter and blob splitting
//****************************************************************************/
static void test_values_blobs() {
  const cv::Mat img = makeScene();
  cv::Mat bin; cv::threshold(img, bin, 150, 255, cv::THRESH_BINARY);
  CHECK(sumOf(bin) == 136170);

  auto closeTo = [](const cv::Point2d & p, double x, double y) { return std::fabs(p.x - x) < 1e-5 && std::fabs(p.y - y) < 1e-5; };

  // the two touching circles are one blob, the rectangle the other
  for(int type : { cvl::labeling::NEAREST_NEIGHBOURS, cvl::labeling::NEXT_NEAREST_NEIGHBOURS }) {
    cvl::blobs_t blobs;
    cvl::labeling::get(bin, type, 3, blobs, img);
    CHECK(blobs.size() == 2);
    CHECK(blobs[0].size() == 394 && blobs[0].roi == cv::Rect(21, 21, 31, 19));
    CHECK(closeTo(blobs[0].baricenter, 35.631980, 31.228426));
    CHECK(blobs[1].size() == 140 && blobs[1].roi == cv::Rect(80, 50, 14, 10));
    CHECK(closeTo(blobs[1].baricenter, 87.0, 55.0));
  }

  std::vector<cv::Point> ci, ce;
  cvl::contours::get(bin, cvl::contours::INTERNAL, ci);
  cvl::contours::get(bin, cvl::contours::EXTERNAL, ce);
  CHECK(ci.size() == 115 && ce.size() == 123);

  // pixels of the first blob with their intensity
  std::vector<cv::Point3i> px;
  for(int y=20; y<42; ++y) for(int x=20; x<52; ++x)
    if(bin.at<uchar>(y,x)) px.push_back(cv::Point3i(x, y, img.at<uchar>(y,x)));
  CHECK(closeTo(cvl::baricenter::get(px, "GEOMETRIC"),              35.631980, 31.228426));
  CHECK(closeTo(cvl::baricenter::get(px, "MAX_INTENSITY"),          30.5,      21.5));
  CHECK(closeTo(cvl::baricenter::get(px, "MAX_INTENSITY_WEIGHTED"), 35.316249, 31.183154));
  CHECK(closeTo(cvl::baricenter::get(px, "LOW_INTENSITY"),          44.5,      39.5));
  CHECK(closeTo(cvl::baricenter::get(px, "LOW_INTENSITY_WEIGHTED"), 37.207812, 31.454383));

  // FIXED: every blob becomes a (2*radius-1)^2 square around its baricenter
  {
    cvl::blobs_t blobs;
    cvl::labeling::get(bin, cvl::labeling::NEXT_NEAREST_NEIGHBOURS, 3, blobs, img);
    cv::Mat on = img.clone(), ori = img.clone();
    cvl::blobsplitting::get(blobs, on, ori, "FIXED", 100, 20, 5, false, false, 4, cvl::labeling::NEXT_NEAREST_NEIGHBOURS);
    CHECK(blobs.size() == 2 && blobs[0].size() == 49 && blobs[1].size() == 49);
    CHECK(closeTo(blobs[0].baricenter, 35.5, 31.5) && closeTo(blobs[1].baricenter, 87.5, 55.5));
  }

  // regression: ERODE on a blob that fills its bounding box (the rectangle)
  // never returned, because no pixel had a background neighbour inside the roi
  {
    cvl::blobs_t blobs;
    cvl::labeling::get(bin, cvl::labeling::NEXT_NEAREST_NEIGHBOURS, 3, blobs, img);
    cv::Mat on = img.clone(), ori = img.clone();
    cvl::blobsplitting::get(blobs, on, ori, "ERODE", 100, 20, 5, false, false, 4, cvl::labeling::NEXT_NEAREST_NEIGHBOURS);
    CHECK(blobs.size() == 2);
  }

  // ERODE really splits: two 11x11 squares joined by a 3 pixel thick bridge.
  // Each pass peels the 4-connected border: after two passes the bridge is
  // gone and each square is 7x7 plus the 4 pixels of the junction that never
  // had a background neighbour (53 pixels), and the total mass is below exitMass.
  {
    cv::Mat two = cv::Mat::zeros(21, 41, CV_8UC1);
    cv::rectangle(two, cv::Rect(5, 5, 11, 11),  cv::Scalar(200), cv::FILLED);
    cv::rectangle(two, cv::Rect(25, 5, 11, 11), cv::Scalar(200), cv::FILLED);
    cv::rectangle(two, cv::Rect(16, 9, 9, 3),   cv::Scalar(200), cv::FILLED);
    cvl::blobs_t blobs;
    cvl::labeling::get(two, cvl::labeling::NEXT_NEAREST_NEIGHBOURS, 3, blobs, two);
    CHECK(blobs.size() == 1 && blobs[0].size() == 269);
    cvl::blobsplitting::get(blobs, two, two, "ERODE", 100, 120, 5, false, false, 0, cvl::labeling::NEXT_NEAREST_NEIGHBOURS);
    CHECK(blobs.size() == 2 && blobs[0].size() == 53 && blobs[1].size() == 53);
    CHECK(blobs[0].roi == cv::Rect(7, 7, 9, 7) && blobs[1].roi == cv::Rect(25, 7, 9, 7));
    CHECK(closeTo(blobs[0].baricenter, 547.0 / 53 + 0.5, 10.5) && closeTo(blobs[1].baricenter, 1573.0 / 53 + 0.5, 10.5));
  }
}

//****************************************************************************/
// values: chessboard / circles grid detection and subpixel refinement
//****************************************************************************/
static void test_values_chessboard() {
  // 7x5 inner corners, 40 pixel squares: the corners are at (79.5 + 40*c, 79.5 + 40*r)
  int sq = 40; cv::Size pattern(7, 5);
  cv::Mat board(sq * (pattern.height + 3), sq * (pattern.width + 3), CV_8UC1, cv::Scalar(255));
  for(int r=0; r<pattern.height+1; ++r) for(int c=0; c<pattern.width+1; ++c)
    if((r + c) % 2 == 0) cv::rectangle(board, cv::Rect(sq + c*sq, sq + r*sq, sq, sq), cv::Scalar(0), cv::FILLED);
  cv::GaussianBlur(board, board, cv::Size(3,3), 0);

  // every detected corner must sit on a corner of the grid, each one once
  auto onGrid = [&](const std::vector<cv::Point2f> & corners, float tol) {
    std::vector<int> hits(35, 0);
    for(auto & p : corners) {
      int c = (int)std::lround((p.x - 79.5f) / sq), r = (int)std::lround((p.y - 79.5f) / sq);
      if(c < 0 || c >= 7 || r < 0 || r >= 5) return false;
      if(std::fabs(p.x - (79.5f + sq*c)) > tol || std::fabs(p.y - (79.5f + sq*r)) > tol) return false;
      hits[(size_t)r*7 + (size_t)c]++;
    }
    for(int v : hits) if(v != 1) return false;
    return true;
  };

  for(const char * algo : { "old", "new" }) {
    std::vector<cv::Point2f> corners;
    CHECK(cvl::chessboard::get(board, pattern, corners, "checkerboard", algo));
    CHECK(corners.size() == 35 && onGrid(corners, 0.5f));
    cvl::subpixel::get(board, corners, 15, "old");
    CHECK(onGrid(corners, 0.05f));
  }

  // asymmetric 4x5 circles grid, centers at ((2*j + i%2)*170 + 170, i*170 + 170)
  cv::Size grid(4, 5); int step = 170;
  cv::Mat dots(step * (grid.height + 2), step * (2*grid.width + 2), CV_8UC1, cv::Scalar(255));
  for(int i=0; i<grid.height; ++i) for(int j=0; j<grid.width; ++j)
    cv::circle(dots, cv::Point((2*j + i%2) * step + step, i*step + step), 62, cv::Scalar(0), cv::FILLED, cv::LINE_AA);
  std::vector<cv::Point2f> centers;
  CHECK(cvl::chessboard::get(dots, grid, centers, "circles"));
  CHECK(centers.size() == 20);
  double sx = 0, sy = 0;
  for(auto & p : centers) { sx += p.x; sy += p.y; }
  CHECK(std::fabs(sx / 20 - 748.0) < 0.5 && std::fabs(sy / 20 - 510.0) < 0.5);
}

//****************************************************************************/
// values: pose from a synthetic stereo pair with known ground truth
//****************************************************************************/
static void test_values_pose() {
  double Kd[9] = { 800, 0, 320,  0, 800, 240,  0, 0, 1 };
  cv::Mat K = cv::Mat(3, 3, CV_64FC1, Kd).clone();
  std::vector<double> dist = { 0, 0, 0, 0, 0 };
  std::vector<cv::Point3d> obj;
  for(int i=0; i<5; ++i) for(int j=0; j<7; ++j) obj.push_back(cv::Point3d(j*0.03, i*0.03, ((i*j) % 3) * 0.01));
  double rl[3] = { 0.1, -0.2, 0.05 },  tl[3] = { -0.08, -0.05, 0.6 };
  double rr[3] = { 0.12, 0.15, 0.02 }, tr[3] = { -0.15, -0.06, 0.65 };
  cv::Mat rvL = cv::Mat(3, 1, CV_64FC1, rl).clone(), tL = cv::Mat(3, 1, CV_64FC1, tl).clone();
  cv::Mat rvR = cv::Mat(3, 1, CV_64FC1, rr).clone(), tR = cv::Mat(3, 1, CV_64FC1, tr).clone();
  std::vector<cv::Point2d> left, right;
  cv::projectPoints(obj, rvL, tL, K, dist, left);
  cv::projectPoints(obj, rvR, tR, K, dist, right);

  // ground truth: pose of the left camera in the frame of the right one
  cv::Mat Rl, Rr;
  cv::Rodrigues(rvL, Rl); cv::Rodrigues(rvR, Rr);
  cv::Mat Rgt = Rl * Rr.t();
  cv::Mat Tgt = tL - Rgt * tR;

  auto shapeOk = [](const cv::Mat & R, const cv::Mat & T, const cv::Mat & R2, const cv::Mat & T2) {
    return R.size() == cv::Size(3,3) && R.type() == CV_64FC1 && T.size() == cv::Size(1,3) && T.type() == CV_64FC1 &&
           cv::norm(R2, cv::Mat::eye(3, 3, CV_64FC1), cv::NORM_INF) == 0 && T2.size() == cv::Size(1,3) && cv::norm(T2, cv::NORM_INF) == 0;
  };

  cv::Mat RL, TL, RR, TR;
  cvl::pose::solvePnP(obj, left, right, K, dist, K, dist, RL, TL, RR, TR);
  CHECK(shapeOk(RL, TL, RR, TR));
  CHECK(cv::norm(RL, Rgt, cv::NORM_INF) < 1e-4 && cv::norm(TL, Tgt, cv::NORM_INF) < 1e-4);

  // regression: stereoCalibrate() used to throw (double points, const intrinsics)
  cvl::pose::stereoCalibrate(obj, left, right, K, dist, K, dist, cv::Size(640, 480), RL, TL, RR, TR);
  CHECK(shapeOk(RL, TL, RR, TR));
  CHECK(cv::norm(RL, Rgt, cv::NORM_INF) < 1e-3 && cv::norm(TL, Tgt, cv::NORM_INF) < 1e-3);

  // recoverPose: same rotation, translation known only up to scale (set to camDistance)
  cvl::pose::recoverPose(left, right, K, dist, K, dist, 0.1, RL, TL, RR, TR);
  CHECK(shapeOk(RL, TL, RR, TR));
  CHECK(cv::norm(RL, Rgt, cv::NORM_INF) < 1e-3);
  CHECK(std::fabs(cv::norm(TL) - 0.1) < 1e-9);
  CHECK(cv::norm(TL / cv::norm(TL), Tgt / cv::norm(Tgt), cv::NORM_INF) < 1e-3);
}

//****************************************************************************/
// values: resize, image I/O round trip and drawing
//****************************************************************************/
static void test_values_io_draw() {
  const cv::Mat img = makeScene();

  cv::Mat half = cvl::resize(img, 50);
  CHECK(half.size() == cv::Size(64, 48) && near(sumOf(half), 203764));
  cv::Mat big = cvl::resize(img, 150);
  CHECK(big.size() == cv::Size(192, 144) && near(sumOf(big), 1828070));
  CHECK(cvl::resize(img, 33).size() == cv::Size(42, 32));
  CHECK(cvl::scaleRect(cv::Rect(10, 10, 21, 31), 1.5) == cv::Rect(5, 3, 32, 46));

  // lossless formats must round-trip bit by bit, with the same type
  auto same = [](const cv::Mat & a, const cv::Mat & b) {
    return a.size() == b.size() && a.type() == b.type() && cv::norm(a, b, cv::NORM_INF) == 0;
  };
  cv::Mat img16; img.convertTo(img16, CV_16U, 200);
  cv::Mat color; cv::cvtColor(img, color, cv::COLOR_GRAY2BGR);
  color.at<cv::Vec3b>(3,3) = cv::Vec3b(10, 20, 30);
  cvl::save(img,   tmpPath("g8.png"));
  cvl::save(img16, tmpPath("g16.png"));
  cvl::save(img16, tmpPath("g16.tif"));
  cvl::save(color, tmpPath("bgr.png"));
  CHECK(same(cvl::open(tmpPath("g8.png")), img));
  CHECK(same(cvl::open16bitC1(tmpPath("g16.png")), img16));
  CHECK(same(cvl::open16bitC1(tmpPath("g16.tif")), img16));
  CHECK(same(cvl::open(tmpPath("bgr.png")), color));
  cv::Mat gray = cvl::open(tmpPath("bgr.png"), cv::IMREAD_GRAYSCALE);
  CHECK(gray.type() == CV_8UC1 && gray.size() == img.size());
  CHECK(cvl::open(tmpPath("g8.png"), 50.0).size() == cv::Size(64, 48));

  // drawing without text: integer rasterization, exact
  cv::Mat canvas(120, 160, CV_8UC3, cv::Scalar::all(0));
  cvl::drawString(canvas, "123", cv::Point(10, 10), cvl::yellow);
  cvl::drawNumber(canvas, 42, cv::Point(10, 30), cvl::red);
  cvl::drawParabola(canvas, cv::Vec3d(0.01, -1, 50), cvl::lime);
  cvl::draw::dashedCircle(canvas, cv::Point(50, 50), 20, 5, 5, cv::Scalar(0, 0, 255));
  cvl::draw::cross(canvas, cv::Point2f(90, 50), 3, cv::Scalar(255, 255, 0));
  CHECK(sumOf(canvas) == 86235);

  // text: the glyphs depend on the font built into OpenCV, so only check that the text is drawn and centered where asked
  for(double angle : { 0.0, 30.0, 90.0 }) {
    cv::Mat text(200, 240, CV_8UC3, cv::Scalar::all(0));
    cvl::drawRotatedText(text, "test 123", cv::Point(120, 100), angle, 0.6, cv::Scalar(0, 255, 0));
    cv::Mat ink; cv::cvtColor(text, ink, cv::COLOR_BGR2GRAY);
    CHECK(cv::countNonZero(ink) > 100);
    cv::Rect box = cv::boundingRect(ink);
    CHECK(std::abs(box.x + box.width / 2 - 120) <= 6 && std::abs(box.y + box.height / 2 - 100) <= 6);
  }
}

//****************************************************************************/
// main
//****************************************************************************/
int main() {

  // su macOS il driver OpenCL Apple/Intel crasha in modo intermittente
  // (fuori dal codice CVL); cv::ocl::setUseOpenCL(false) non basta perche'
  // vale solo per il thread chiamante e il detector subpixel usa parallel_for_,
  // quindi disabilito il runtime OpenCL a livello di processo prima che
  // OpenCV lo inizializzi
  setenv("OPENCV_OPENCL_RUNTIME", "disabled", 1);

  char tmpl[] = "/tmp/cvl_test_XXXXXX";
  char * dir = mkdtemp(tmpl);
  if(dir == nullptr) { fprintf(stderr, "cannot create temp dir\n"); return 1; }
  g_tmpDir = dir;

  test_labeling();
  test_finalize_order();
  test_background();
  test_threshold();
  test_blobsplitting();
  test_clustering();
  test_clustering_grid();
  test_labeling_details();
  test_convert();
  test_contours();
  test_baricenter();
  test_subpixel();
  test_deflickering();
  test_loaders();
  test_colors();
  test_io();
  test_opencv_helpers();
  test_enhance();
  test_denoising();
  test_blob_draw();

  test_values_threshold();
  test_threshold_otsu_mask();
  test_values_enhance();
  test_values_denoising();
  test_values_convert();
  test_values_background();
  test_values_blobs();
  test_values_chessboard();
  test_values_pose();
  test_values_io_draw();

  // best-effort cleanup of the temp files
  std::error_code ec;
  std::filesystem::remove_all(g_tmpDir, ec);
  if(ec) fprintf(stderr, "warning: could not remove %s\n", g_tmpDir.c_str());

  printf("ALL %d CHECKS PASSED\n", checks);
  return 0;
}
