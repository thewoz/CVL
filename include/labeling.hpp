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

#ifndef _H_CVL_LABELING_H_
#define _H_CVL_LABELING_H_

#ifndef _H_CVL_H_
  #error "Do not include this header directly; include <cvl/cvl.hpp> instead."
#endif

#include <cstdlib>
#include <cstdio>

#include <vector>
#include <string>
#include <utility>

//*****************************************************************************
// namespace cvl::labeling
//*****************************************************************************
namespace cvl::labeling {

  enum { NEAREST_NEIGHBOURS, NEXT_NEAREST_NEIGHBOURS };

  //*****************************************************************************
  // get
  //*****************************************************************************
  // Label connected components and return them as blobs.
  inline void get(const cv::Mat & src, int neighboursType, size_t minClusterMass, cvl::blobs_t & blobs, const cv::Mat & original, const cv::Point & offset = cv::Point(0,0)) {

    if(src.empty() || src.type() != CV_8UC1) {
      cvl::log::error("cvl::labeling::get() error: the input image must be a non-empty CV_8UC1 image\n");
    }

    // le intensità dei blob vengono lette da original con at<uchar>
    if(original.empty() || original.type() != CV_8UC1) {
      cvl::log::error("cvl::labeling::get() error: the original image must be a non-empty CV_8UC1 image\n");
    }

    bool eight_connectivity = true;

    if(neighboursType == NEAREST_NEIGHBOURS) {
      eight_connectivity = false;
    }

    if(neighboursType != NEAREST_NEIGHBOURS && neighboursType != NEXT_NEAREST_NEIGHBOURS) {

      cvl::log::error("cvl::labeling::get() error: unknown connectivity type\n"
                      "You can choose between:\n"
                      "      NEAREST_NEIGHBOURS, NEXT_NEAREST_NEIGHBOURS\n");

    }

    // componenti connesse con OpenCV: labels vale 0 sullo sfondo e 1..count-1 sui blob
    cv::Mat labels;

    int count = cv::connectedComponents(src, labels, eight_connectivity ? 8 : 4, CV_32S);

    // OpenCV non garantisce l'ordine dei label: li rinumero nell'ordine in cui
    // compare il primo pixel di ogni componente scorrendo l'immagine per righe,
    // e intanto conto la massa di ogni componente
    std::vector<int> order((size_t)count, -1);

    std::vector<size_t> mass;

    for(int y=0; y<labels.rows; ++y) {

      const int * row = labels.ptr<int>(y);

      for(int x=0; x<labels.cols; ++x) {

        if(row[x] == 0) continue;

        int & index = order[(size_t)row[x]];

        if(index < 0) {
          index = (int)mass.size();
          mass.push_back(0);
        }

        ++mass[(size_t)index];

      }

    }

    // i blob sotto la massa minima non vengono nemmeno raccolti
    std::vector<cvl::blob_t> foundBlobs(mass.size());

    for(size_t i=0; i<mass.size(); ++i)
      if(mass[i] >= minClusterMass) foundBlobs[i].pixels.reserve(mass[i]);

    for(int y=0; y<labels.rows; ++y) {

      const int * row = labels.ptr<int>(y);

      for(int x=0; x<labels.cols; ++x) {

        if(row[x] == 0) continue;

        size_t index = (size_t)order[(size_t)row[x]];

        if(mass[index] < minClusterMass) continue;

        foundBlobs[index].add(x+offset.x, y+offset.y, original.at<uchar>(y+offset.y, x+offset.x));

      }

    }

    blobs.clear();

    for(size_t i=0; i<foundBlobs.size(); ++i)
      if(mass[i] >= minClusterMass) blobs.add(std::move(foundBlobs[i]));

    blobs.finalize();

  }

} /* namespace cvl::labeling */


#endif /* _H_CVL_LABELING_H_ */
