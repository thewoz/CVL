/*
 * GNU GENERAL PUBLIC LICENSE
 *
 * Copyright (C) 2021-2026
 * Created by Leonardo Parisi (leonardo.parisi[at]gmail.com)
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#ifndef _H_CVL_BACKGROUND_H_
#define _H_CVL_BACKGROUND_H_

#ifndef _H_CVL_H_
  #error "Do not include this header directly; include <cvl/cvl.hpp> instead."
#endif

#include <cstdlib>
#include <cstdio>

#include <vector>
#include <string>
#include <cstring>

//*****************************************************************************
// namespace cvl::background
//*****************************************************************************
namespace cvl::background {

  //*****************************************************************************
  // lightest
  //*****************************************************************************
  // Build a background image taking the maximum value for each pixel.
  inline void lightest(const std::vector<cv::Mat> & src, cv::Mat & dst) {

    if(dst.empty()) dst.create(src[0].size(), src[0].type());

    // Metto tutti i pixel a 0
    dst.setTo(cv::Scalar(0,0,0));

    for(size_t i=0; i<src.size(); ++i)
      cv::max(src[i], dst, dst);

  }

  //*****************************************************************************
  // darkest
  //*****************************************************************************
  // Build a background image taking the minimum value for each pixel.
  inline void darkest(const std::vector<cv::Mat> & src, cv::Mat & dst) {

    // parto dalla prima immagine: un valore iniziale fisso (255) sarebbe
    // sbagliato con le immagini a 16 bit
    src[0].copyTo(dst);

    for(size_t i=1; i<src.size(); ++i)
      cv::min(src[i], dst, dst);

  }

  //*****************************************************************************
  // median
  //*****************************************************************************
  // Build a background image taking the per-pixel median.
  inline void median(const std::vector<cv::Mat> & src, cv::Mat & dst) {

    // l'accesso per riga assume CV_8UC1 e immagini tutte della stessa dimensione
    for(size_t i=0; i<src.size(); ++i)
      if(src[i].type() != CV_8UC1 || src[i].size() != src[0].size())
        cvl::log::error("cvl::background::median() error: the input images must be CV_8UC1 and all of the same size\n");

    if(dst.empty()) dst.create(src[0].size(), src[0].type());
    else if(dst.type() != CV_8UC1 || dst.size() != src[0].size())
      cvl::log::error("cvl::background::median() error: dst must be empty or a CV_8UC1 image of the same size as the input\n");

    int histo[256];

    int median_index = (int) ((src.size() + 1) / 2);

    // row pointers for every input image (reused row by row)
    std::vector<const uchar *> srcRow(src.size());

    // tutte le immagini hanno la stessa dimensione (verificato sopra)
    for(int y=0; y<src[0].rows; ++y){

      for(size_t index=0; index<src.size(); ++index)
        srcRow[index] = src[index].ptr<uchar>(y);

      uchar * dstRow = dst.ptr<uchar>(y);

      for(int x=0; x<src[0].cols; ++x){

        memset(histo, 0, sizeof(int) * 256);

        for(size_t index=0; index<src.size(); ++index)
          histo[srcRow[index][x]]++;

        int comulative = 0;

        for(int i=0; i<256; ++i){

          comulative += histo[i];

          if(comulative >= median_index) {

            dstRow[x] = (uchar)i;

            break;

          }

        }
      }
    }

  }

  //*****************************************************************************
  // moda
  //*****************************************************************************
  // Build a background image taking the per-pixel mode (most frequent value).
  inline void moda(const std::vector<cv::Mat> & src, cv::Mat & dst) {

    // l'accesso per riga assume CV_8UC1 e immagini tutte della stessa dimensione
    for(size_t i=0; i<src.size(); ++i)
      if(src[i].type() != CV_8UC1 || src[i].size() != src[0].size())
        cvl::log::error("cvl::background::moda() error: the input images must be CV_8UC1 and all of the same size\n");

    if(dst.empty()) dst.create(src[0].size(), src[0].type());
    else if(dst.type() != CV_8UC1 || dst.size() != src[0].size())
      cvl::log::error("cvl::background::moda() error: dst must be empty or a CV_8UC1 image of the same size as the input\n");

    int histo[256];

    // row pointers for every input image (reused row by row)
    std::vector<const uchar *> srcRow(src.size());

    // tutte le immagini hanno la stessa dimensione (verificato sopra)
    for(int y=0; y<src[0].rows; ++y){

      for(size_t index=0; index<src.size(); ++index)
        srcRow[index] = src[index].ptr<uchar>(y);

      uchar * dstRow = dst.ptr<uchar>(y);

      for(int x=0; x<src[0].cols; ++x){

        memset(histo, 0, sizeof(int) * 256);

        for(size_t index=0; index<src.size(); ++index)
          histo[srcRow[index][x]]++;

        int max = 0;
        int moda_index = 0;

        for(int i=0; i<256; ++i){

          if(max < histo[i]) {

            max = histo[i];

            moda_index = i;

          }

        } // for i

        dstRow[x] = (uchar)moda_index;

      }

    }

  }

  //*****************************************************************************
  // avg
  //*****************************************************************************
  // Build a background image taking the per-pixel average.
  // The output has the same type as the input images.
  inline void avg(const std::vector<cv::Mat> & src, cv::Mat & dst) {

    // a 16 bit la somma in float perderebbe precisione oltre i 256 frame
    int depth = (src[0].depth() == CV_8U) ? CV_32F : CV_64F;

    cv::Mat avgTemp = cv::Mat::zeros(src[0].size(), CV_MAKETYPE(depth, src[0].channels()));

    // cv::accumulate converts the source to the accumulator type,
    // so no explicit per-frame conversion is needed
    for(size_t i=0; i<src.size(); ++i)
      cv::accumulate(src[i], avgTemp);

    avgTemp.convertTo(dst, src[0].depth(), 1.0 / (double) src.size());

  }

  //*****************************************************************************
  // bucket
  //*****************************************************************************
  // Foreground of the first frame: pixels within +-10 of the per-pixel median are set
  // to 0, the others keep the first-frame value (not dispatched by get()).
  inline void bucket(const std::vector<cv::Mat> & src, cv::Mat & dst){

    int delta = 10;

    median(src, dst);

    for(int y=0; y<src[0].rows; ++y){

      const uchar * srcRow = src[0].ptr<uchar>(y);
      uchar * dstRow = dst.ptr<uchar>(y);

      for(int x=0; x<src[0].cols; ++x){

        int pixelOri = srcRow[x];
        int pixelBgr = dstRow[x];

        if((pixelOri <= (pixelBgr + delta)) && (pixelOri >= (pixelBgr - delta))){
          dstRow[x] = 0;
        } else {
          dstRow[x] = (uchar)pixelOri;
        }

      }

    }

  }

  //*****************************************************************************
  // fixed
  //*****************************************************************************
  // Copy pixels above a threshold from the source to the destination.
  inline void fixed(const cv::Mat & src, cv::Mat & dst, uchar value) {

    // l'accesso per riga assume CV_8UC1
    if(src.type() != CV_8UC1)
      cvl::log::error("cvl::background::fixed() error: the input image must be a CV_8UC1 image\n");

    if(dst.empty()) dst = cv::Mat::zeros(src.size(), src.type());
    else if(dst.type() != CV_8UC1 || dst.size() != src.size())
      cvl::log::error("cvl::background::fixed() error: dst must be empty or a CV_8UC1 image of the same size as the input\n");

    for(int y=0; y<src.rows; ++y) {
      const uchar * srcRow = src.ptr<uchar>(y);
      uchar * dstRow = dst.ptr<uchar>(y);
      for(int x=0; x<src.cols; ++x) {
        if(srcRow[x] >= value) dstRow[x] = srcRow[x];
      }
    }

  }

  //*****************************************************************************
  // get
  //*****************************************************************************
  // Dispatch background evaluation by name (LIGHTEST, DARKEST, MEDIAN, MODA, AVG, FIXED, NONE).
  inline void get(const std::vector<cv::Mat> & src, cv::Mat & dst, const std::string & algo, uchar value = 0) {

    if(src.empty()) {
      cvl::log::error("cvl::background::get() error: the input image list is empty\n");
    }

    int index = (int)(src.size() * 0.5);

    if(algo.compare("LIGHTEST") == 0)
      return lightest(src, dst);

    if(algo.compare("DARKEST") == 0)
      return darkest(src, dst);

    if(algo.compare("MEDIAN") == 0)
      return median(src, dst);

    if(algo.compare("MODA") == 0)
      return moda(src, dst);

    if(algo.compare("AVG") == 0)
      return avg(src, dst);

    if(algo.compare("NONE") == 0)
      return (void) src[(size_t)index].copyTo(dst);

    if(algo.compare("FIXED") == 0)
      return fixed(src[(size_t)index], dst, value);

    cvl::log::error("cvl::background::get() error: unknown background type '%s'\n"
                    "You can choose between:\n"
                    "    LIGHTEST, DARKEST, MEDIAN, MODA, AVG, FIXED or NONE\n", algo.c_str());

  }

} /* namespace cvl::background */

#endif /* _H_CVL_BACKGROUND_H_ */
