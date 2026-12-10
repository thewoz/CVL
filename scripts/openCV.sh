#!/bin/bash

# Download, build and install OpenCV 5.x (macOS and Linux).
#
# Usage:
#   ./scripts/openCV.sh [--dnn] [--contrib]
#
#   --dnn       build also the dnn module (deep learning inference)
#   --contrib   build also the opencv_contrib modules (ximgproc, xfeatures2d,
#               tracking, ml, ...); the ones that need dnn (text, dnn_superres,
#               wechat_qrcode, dnn_objdetect) are built only together with --dnn
#
# Environment:
#   OPENCV_VERSION   version to install (default: the latest 5.x release)
#   PREFIX           install prefix (default: /usr/local)
#
# OpenCV 5 installs its headers in $PREFIX/include/opencv5 and its pkg-config
# file as opencv5.pc, but the unversioned libraries (libopencv_core.dylib/.so,
# ...) have the same names as the OpenCV 4 ones: installing in the same prefix
# of an OpenCV 4 makes `pkg-config --libs opencv4` link the OpenCV 5 libraries.
# Use a separate PREFIX to keep both.

set -e

PREFIX="${PREFIX:-/usr/local}"

WITH_DNN='OFF'
WITH_CONTRIB='OFF'

for arg in "$@"; do
  case "$arg" in
    --dnn)     WITH_DNN='ON' ;;
    --contrib) WITH_CONTRIB='ON' ;;
    *) echo "usage: $0 [--dnn] [--contrib]" >&2; exit 1 ;;
  esac
done

if [[ "$OSTYPE" == "linux-gnu"* ]]; then

  sudo apt install -y build-essential cmake git wget unzip pkg-config
  sudo apt install -y libtbb-dev libeigen3-dev

  sudo apt install -y libdc1394-dev libavcodec-dev libavformat-dev libswscale-dev \
                      libtheora-dev libvorbis-dev libxvidcore-dev libx264-dev yasm \
                      libopencore-amrnb-dev libopencore-amrwb-dev libv4l-dev libxine2-dev

  sudo apt install -y qtbase5-dev qtdeclarative5-dev

  PLATFORM_FLAGS="-DWITH_TBB=ON -DWITH_OPENEXR=OFF"

  NPROC=$(nproc)

elif [[ "$OSTYPE" == "darwin"* ]]; then

  # install only what is missing: `brew install` on an installed package would
  # upgrade it together with all its dependencies
  for pkg in wget qt6 ffmpeg pkg-config cmake; do
    brew list --versions "$pkg" > /dev/null 2>&1 || brew install "$pkg"
  done

  PLATFORM_FLAGS="-DOPENCV_OSX_USE_ACCELERATE_NEW_LAPACK=ON"

  NPROC=$(sysctl -n hw.ncpu)

else

  echo "error: unsupported platform '$OSTYPE'" >&2
  exit 1

fi

# Latest 5.x release (no alpha/beta/rc), unless OPENCV_VERSION is given
if [[ -z "${OPENCV_VERSION}" ]]; then
  OPENCV_VERSION=$(git ls-remote --tags --refs https://github.com/opencv/opencv.git '5.*' \
                   | sed 's|.*refs/tags/||' | grep -E '^5\.[0-9]+\.[0-9]+$' | sort -V | tail -1)
fi

if [[ -z "${OPENCV_VERSION}" ]]; then
  echo "error: unable to find the latest OpenCV 5.x release; set OPENCV_VERSION" >&2
  exit 1
fi

echo "Installing OpenCV ${OPENCV_VERSION} in ${PREFIX} (dnn: ${WITH_DNN}, contrib: ${WITH_CONTRIB})"

# Modules renamed/split in OpenCV 5: calib3d -> calib + geometry + stereo,
# features2d -> features; ml and gapi moved to opencv_contrib.
CMAKE_FLAGS="-DCMAKE_BUILD_TYPE=RELEASE -DCMAKE_INSTALL_PREFIX=${PREFIX} \
             -DOPENCV_GENERATE_PKGCONFIG=ON -DBUILD_SHARED_LIBS=ON \
             -DWITH_QT=ON \
             -DBUILD_EXAMPLES=OFF -DBUILD_DOCS=OFF -DBUILD_TESTS=OFF -DBUILD_PERF_TESTS=OFF \
             -DBUILD_ZLIB=OFF -DBUILD_JAVA=OFF -DBUILD_opencv_dnn=${WITH_DNN} \
             -DOPENCV_FORCE_3RDPARTY_BUILD=OFF ${PLATFORM_FLAGS}"

# sudo only where the install prefix is not writable by the user
SUDO=''
mkdir -p "${PREFIX}" 2>/dev/null || true
if [[ ! -w "${PREFIX}" ]]; then SUDO='sudo'; fi

wget https://github.com/opencv/opencv/archive/refs/tags/${OPENCV_VERSION}.zip
unzip -q ${OPENCV_VERSION}.zip && rm ${OPENCV_VERSION}.zip
mv opencv-${OPENCV_VERSION} OpenCV

if [[ "${WITH_CONTRIB}" == "ON" ]]; then
  # same version of the main repository
  wget https://github.com/opencv/opencv_contrib/archive/refs/tags/${OPENCV_VERSION}.zip
  unzip -q ${OPENCV_VERSION}.zip && rm ${OPENCV_VERSION}.zip
  mv opencv_contrib-${OPENCV_VERSION} OpenCV/contrib
  CMAKE_FLAGS="${CMAKE_FLAGS} -DOPENCV_EXTRA_MODULES_PATH=$(pwd)/OpenCV/contrib/modules"
fi

cd OpenCV && mkdir build && cd build

cmake ${CMAKE_FLAGS} ..

make -j${NPROC}

# installs also ${PREFIX}/lib/pkgconfig/opencv5.pc
${SUDO} make install

if [[ "$OSTYPE" == "linux-gnu"* ]]; then sudo ldconfig; fi

cd ../..

${SUDO} rm -R OpenCV

if [[ "${PREFIX}" != "/usr/local" && "${PREFIX}" != "/usr" ]]; then
  echo ""
  echo "OpenCV ${OPENCV_VERSION} installed in ${PREFIX}; to let pkg-config find it:"
  echo "  export PKG_CONFIG_PATH=${PREFIX}/lib/pkgconfig:\$PKG_CONFIG_PATH"
fi


# PER ISTALLARE USANDO QT5
#-DCMAKE_DISABLE_FIND_PACKAGE_Qt6=ON -DQt5_DIR=/usr/local/Cellar/qt@5/5.15.17/lib/cmake/Qt5
