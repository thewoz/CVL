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

#ifndef _H_CVL_THRESHOLD_H_
#define _H_CVL_THRESHOLD_H_

#ifndef _H_CVL_H_
  #error "Do not include this header directly; include <cvl/cvl.hpp> instead."
#endif

#include <cstdlib>
#include <cstdio>

#include <string>
#include <vector>
#include <cmath>
#include <cfloat>
#include <algorithm>

//*****************************************************************************
// namespace cvl::threshold
//*****************************************************************************
namespace cvl::threshold {

  //*****************************************************************************
  // namespace utils
  //*****************************************************************************
  namespace utils {

    //*****************************************************************************
    // checkMask
    //*****************************************************************************
    // La maschera, se presente, deve essere CV_8UC1 e della stessa dimensione
    // dell'input: altrimenti cv::bitwise_and lancerebbe una cv::Exception non
    // gestita (terminate) invece dell'errore fail-fast di libreria.
    inline void checkMask(const cv::Mat & src, const cv::Mat & mask, const char * caller) {

      if(!mask.empty() && (mask.type() != CV_8UC1 || mask.size() != src.size()))
        cvl::log::error("%s error: the mask must be a CV_8UC1 image of the same size as the input\n", caller);

    }

    //*****************************************************************************
    // otsu
    //*****************************************************************************
    // Compute the Otsu threshold on the pixels of the mask (all of them if the
    // mask is empty), without applying it. Returns 0 if the mask selects no pixel.
    inline int otsu(const cv::Mat & src, const cv::Mat & mask) {

      if(src.empty() || src.type() != CV_8UC1) {
        cvl::log::error("cvl::threshold::otsu() error: the image must be a non-empty CV_8UC1 image\n");
      }

#if CV_VERSION_MAJOR > 4 || (CV_VERSION_MAJOR == 4 && CV_VERSION_MINOR >= 12)

      if(!mask.empty() && !cv::hasNonZero(mask)) return 0;

      // con THRESH_DRYRUN OpenCV calcola solo la soglia, ma con una maschera
      // vuole comunque una destinazione grande quanto l'input
      cv::Mat unused(src.size(), src.type());

      return (int)cv::thresholdWithMask(src, unused, mask, 0, 255, cv::THRESH_BINARY | cv::THRESH_OTSU | cv::THRESH_DRYRUN);

#else

      // cv::thresholdWithMask esiste solo da OpenCV 4.12: calcolo la soglia
      // sull'istogramma dei pixel della maschera, con lo stesso algoritmo di
      // OpenCV (getThreshVal_Otsu_8u)
      if(!mask.empty() && cv::countNonZero(mask) == 0) return 0;

      std::vector<int> histogram(256, 0);

      for(int y=0; y<src.rows; ++y) {

        const uchar * row = src.ptr<uchar>(y);
        const uchar * mrow = mask.empty() ? nullptr : mask.ptr<uchar>(y);

        for(int x=0; x<src.cols; ++x)
          if(mrow == nullptr || mrow[x] != 0) ++histogram[row[x]];

      }

      double total = 0;
      double mu = 0;

      for(int i=0; i<256; ++i) {
        total += histogram[i];
        mu += i * (double)histogram[i];
      }

      mu /= total;

      double q1 = 0;
      double mu1 = 0;
      double maxSigma = 0;

      int threshold = 0;

      for(int i=0; i<256; ++i) {

        double p = histogram[i] / total;

        mu1 *= q1;
        q1 += p;

        double q2 = 1. - q1;

        if(std::min(q1, q2) < FLT_EPSILON || std::max(q1, q2) > 1. - FLT_EPSILON) continue;

        mu1 = (mu1 + i * p) / q1;

        double mu2 = (mu - q1 * mu1) / q2;

        double sigma = q1 * q2 * (mu1 - mu2) * (mu1 - mu2);

        if(sigma > maxSigma) {
          maxSigma = sigma;
          threshold = i;
        }

      }

      return threshold;

#endif

    }

    //*****************************************************************************
    // otsu
    //*****************************************************************************
    // Compute the Otsu threshold ignoring the pixels equal to excludeValue
    // (a value outside [0, 255] excludes nothing).
    inline int otsu(const cv::Mat & src, int excludeValue) {

      if(src.empty() || src.type() != CV_8UC1) {
        cvl::log::error("cvl::threshold::otsu() error: the image must be a non-empty CV_8UC1 image\n");
      }

      if(excludeValue < 0 || excludeValue > 255) return otsu(src, cv::Mat());

      return otsu(src, cv::Mat(src != excludeValue));

    }

    //*****************************************************************************
    // moda
    //*****************************************************************************
    // Compute the mode (most frequent) intensity.
    inline int moda(const cv::Mat & src, cv::Mat mask = cv::Mat(), int valueToSkip = -1) {

      // clono la maschera per non modificare quella del chiamante
      // (histogram8bit con valueToSkip scrive nella maschera, e cv::Mat è una shallow copy)
      if(!mask.empty()) mask = mask.clone();

      cv::Mat histo;
      cvl::histogram8bit(src, histo, mask, valueToSkip);

      float maxFreq = 0;

      int moda = -1;

      for(int color=0; color<256; ++color) {

        if(histo.at<float>(color) > maxFreq) {
          maxFreq = histo.at<float>(color);
          moda = color;
        }

      }

      return moda;

    }

    //*****************************************************************************
    // median
    //*****************************************************************************
    // Compute the median intensity.
    inline int median(const cv::Mat & src, cv::Mat mask = cv::Mat(), int valueToSkip = -1) {

      int countNonZero = src.rows * src.cols;

      // se ci sta definita la maschera o il valore da ignorare
      if(!mask.empty() || valueToSkip != -1) {

        // se la maschera è vuota la definisco (tutti i pixel inizialmente inclusi),
        // altrimenti la clono per non modificare quella del chiamante (cv::Mat è una shallow copy)
        if(mask.empty()) mask = cv::Mat::ones(src.size(), CV_8UC1);
        else             mask = mask.clone();

        countNonZero = 0;

        for(int y=0; y<src.rows; ++y) {

          for(int x=0; x<src.cols; ++x) {

            // se il valore lo devo ignorare modifico la maschera
            if(src.at<uchar>(y,x) == valueToSkip) mask.at<uchar>(y,x) = 0;

            if(mask.at<uchar>(y,x) != 0) ++countNonZero;

          }

        }

      }

      cv::Mat histo;
      cvl::histogram8bit(src, histo, mask);

      int medianPixel = (int)std::round(countNonZero * 0.5);

      int comulativePixel = 0;

      for(int color=0; color<256; ++color) {

        comulativePixel += (int)histo.at<float>(color);

        if(comulativePixel >= medianPixel) return color;

      }

      cvl::log::error("cvl::threshold::median() error: unreachable code reached\n");

      return 0;

    }

    //*****************************************************************************
    // percentile
    //*****************************************************************************
    // Compute a percentile intensity value.
    inline int percentile(const cv::Mat & src, float _percentile, cv::Mat mask = cv::Mat(), int valueToSkip = -1) {

      int countNonZero = src.rows * src.cols;

      // se ci sta definita la maschera o il valore da ignorare
      if(!mask.empty() || valueToSkip != -1) {

        // se la maschera è vuota la definisco (tutti i pixel inizialmente inclusi),
        // altrimenti la clono per non modificare quella del chiamante (cv::Mat è una shallow copy)
        if(mask.empty()) mask = cv::Mat::ones(src.size(), CV_8UC1);
        else             mask = mask.clone();

        countNonZero = 0;

        for(int y=0; y<src.rows; ++y) {
          for(int x=0; x<src.cols; ++x) {

            // se il valore lo devo ignorare modifico la maschera
            if(src.at<uchar>(y,x) == valueToSkip) mask.at<uchar>(y,x) = 0;

            if(mask.at<uchar>(y,x) != 0) ++countNonZero;

          }
        }

      }

      _percentile = (float)std::round((countNonZero / 100.0) * _percentile);

      cv::Mat histo;
      cvl::histogram8bit(src, histo, mask);

      int comulativePixel = 0;

      for(int color=0; color<256; ++color) {

        comulativePixel += (int)histo.at<float>(color);

        if(comulativePixel >= _percentile) return color;

      }

      cvl::log::error("cvl::threshold::percentile() error: unreachable code reached\n");

      return 0;

    }


  } /* namespace utils */


  //*****************************************************************************
  // otsu
  //*****************************************************************************
  // Apply Otsu thresholding to the source image.
  // With a mask the threshold is computed on the pixels of the mask only, and
  // the output is zero outside it.
  inline double otsu(cv::Mat & src, cv::Mat & dst, const cv::Mat & mask = cv::Mat()) {

    utils::checkMask(src, mask, "cvl::threshold::otsu()");

    if(dst.empty()) {
      dst = cv::Mat(src.size(), CV_8UC1);
    }

    // la soglia va calcolata prima di scrivere dst, che può essere src stessa
    double threshold = utils::otsu(src, mask);

    cv::threshold(src, dst, threshold, 255, cv::THRESH_BINARY);

    if(!mask.empty())
      cv::bitwise_and(dst, mask, dst);

    return threshold + 1;

  }

  //*****************************************************************************
  // adaptive
  //*****************************************************************************
  // Apply adaptive thresholding.
  inline double adaptive(cv::Mat & src, cv::Mat & dst, int adaptiveMethod, int thresholdType, int blockSize, double C, const cv::Mat & mask = cv::Mat()) {

    utils::checkMask(src, mask, "cvl::threshold::adaptive()");

    if(dst.empty()) {
      dst = cv::Mat(src.size(), CV_8UC1);
    }

    cv::adaptiveThreshold(src, dst, 255, adaptiveMethod, thresholdType, blockSize, C);

    if(!mask.empty())
      cv::bitwise_and(dst, mask, dst);

    return -1;

  }

  //*****************************************************************************
  // global
  //*****************************************************************************
  // Apply a global threshold using OpenCV's binary threshold.
  // cv::threshold usa un confronto stretto (pixel > soglia): passando threshold - 1
  // la soglia diventa inclusiva (pixel >= threshold). Vale per tutte le funzioni qui sotto.
  inline double global(cv::Mat & src, cv::Mat & dst, double threshold, const cv::Mat & mask = cv::Mat()) {

    if(src.type() != CV_8UC1){
      cvl::log::error("cvl::threshold::global() error: the input image must be a CV_8UC1 image\n");
    }

    utils::checkMask(src, mask, "cvl::threshold::global()");

    if(dst.empty()) {
      dst = cv::Mat(src.size(), CV_8UC1);
    }

    double value = cv::threshold(src, dst, (threshold - 1), 255, cv::THRESH_BINARY) + 1;

    if(!mask.empty())
      cv::bitwise_and(dst, mask, dst);

    return value;

  }

  //*****************************************************************************
  // median
  //*****************************************************************************
  // Apply a median-based threshold with scaling.
  inline double median(cv::Mat & src, cv::Mat & dst, double factor, int valueToSkip, const cv::Mat & mask = cv::Mat()) {

    utils::checkMask(src, mask, "cvl::threshold::median()");

    double threshold = utils::median(src, mask, valueToSkip);

    if(threshold == 0) {
      threshold = factor;
    } else {
      threshold *= factor;
    }

    if(dst.empty()) {
      dst = cv::Mat(src.size(), CV_8UC1);
    }

    double value = cv::threshold(src, dst, (threshold - 1), 255, cv::THRESH_BINARY) + 1;

    if(!mask.empty())
      cv::bitwise_and(dst, mask, dst);

    return value;

  }

  //*****************************************************************************
  // moda
  //*****************************************************************************
  // Apply a mode-based threshold with scaling.
  inline double moda(cv::Mat & src, cv::Mat & dst, double factor, int valueToSkip, const cv::Mat & mask = cv::Mat()) {

    utils::checkMask(src, mask, "cvl::threshold::moda()");

    double threshold = utils::moda(src, mask, valueToSkip);

    if(threshold == 0) {
      threshold = factor;
    } else {
      threshold *= factor;
    }

    if(dst.empty()) {
      dst = cv::Mat(src.size(), CV_8UC1);
    }

    double value = cv::threshold(src, dst, (threshold - 1), 255, cv::THRESH_BINARY) + 1;

    if(!mask.empty())
      cv::bitwise_and(dst, mask, dst);

    return value;

  }

  //*****************************************************************************
  // percentile
  //*****************************************************************************
  // Apply a percentile-based threshold.
  inline double percentile(cv::Mat & src, cv::Mat & dst, double percentile, int valueToSkip, const cv::Mat & mask = cv::Mat()) {

    utils::checkMask(src, mask, "cvl::threshold::percentile()");

    double threshold = utils::percentile(src, (float)percentile, mask, valueToSkip);

    if(dst.empty()) {
      dst = cv::Mat(src.size(), CV_8UC1);
    }

    double value = cv::threshold(src, dst, (threshold - 1), 255, cv::THRESH_BINARY) + 1;

    if(!mask.empty())
      cv::bitwise_and(dst, mask, dst);

    return value;

  }

  //*****************************************************************************
  // get
  //*****************************************************************************
  // Dispatch thresholding by name.
  inline double get(cv::Mat & src, cv::Mat & dst, const std::string & algo, double param1, double param2, int param3, const cv::Mat & mask = cv::Mat()) {

    if(algo.compare("GLOBAL") == 0) {
      return global(src, dst, param1, mask);
    }

    if(algo.compare("MODA") == 0) {
      return moda(src, dst, param1, param3, mask);
    }

    if(algo.compare("MEDIAN") == 0) {
      return median(src, dst, param1, param3, mask);
    }

    if(algo.compare("PERCENTILE") == 0) {
      return percentile(src, dst, param1, param3, mask);
    }

    if(algo.compare("OTSU") == 0) {
      return otsu(src, dst, mask);
    }

    if(algo.compare("ADAPTIVE") == 0) {
      return adaptive(src, dst, cv::ADAPTIVE_THRESH_MEAN_C, cv::THRESH_BINARY, (int)param1, param2, mask);
    }

    cvl::log::error("cvl::threshold::get() error: unknown threshold type '%s'\n"
                    "You can choose between:\n"
                    "      GLOBAL, MEDIAN, MODA, PERCENTILE, OTSU or ADAPTIVE\n", algo.c_str());

    return 0;

  }


} /* namespace cvl::threshold */

#endif /* _H_CVL_THRESHOLD_H_ */
