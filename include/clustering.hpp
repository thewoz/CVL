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

#ifndef _H_CVL_CLUSTERING_H_
#define _H_CVL_CLUSTERING_H_

#ifndef _H_CVL_H_
  #error "Do not include this header directly; include <cvl/cvl.hpp> instead."
#endif

#include <cstdlib>
#include <cstdio>

#include <vector>
#include <algorithm>
#include <cfloat>

//*****************************************************************************
// namespace cvl::clustering
//*****************************************************************************
namespace cvl::clustering {

  constexpr auto distanceOp = [](const blob_t & a, const blob_t & b) { return cv::norm(a.baricenter - b.baricenter); };

  //*****************************************************************************
  // NN
  //*****************************************************************************
  // Cluster blobs using nearest-neighbor distances (median-based threshold).
  inline void NN(const cvl::blobs_t & blobs, std::vector<cvl::blobs_t> & clusters, double factor = 1) {

    clusters.clear();

    // senza blob non c'è nulla da clusterizzare (evita la mediana su un set vuoto)
    if(blobs.size() == 0) return;

    std::vector<std::vector<size_t>> clustersIndex;

    // sui soli baricentri la ricerca dei vicini passa da una griglia spaziale,
    // invece di confrontare ogni coppia di blob
    std::vector<cv::Point2d> baricenters(blobs.size());

    for(size_t i=0; i<blobs.size(); ++i)
      baricenters[i] = blobs[i].baricenter;

    cvl::utils::connectedComponentsMedianFirstNN(baricenters, clustersIndex, factor);

    clusters.resize(clustersIndex.size());

    // per ogni cluster trovato
    for(size_t i=0; i<clustersIndex.size(); ++i) {

      // aggiungo al cluster il blob
      for(size_t j=0; j<clustersIndex[i].size(); ++j)
        clusters[i].add(blobs[clustersIndex[i][j]]);

      // Mi calcolo il baricentro del cluster e rinomino i blob dentro il cluster
      clusters[i].finalize();

    }

  }

  //*****************************************************************************
  // follow
  //*****************************************************************************
  // Re-cluster and return the barycenter of the cluster closest to coords.
  inline cv::Point2d follow(cvl::blobs_t & blobs, const cv::Point2d & coords, std::vector<cvl::blobs_t> & clusters, double factor = 1) {

    // Clusterizzo
    cvl::clustering::NN(blobs, clusters, factor);

    // nessun cluster trovato: lascio i blob invariati e restituisco la posizione richiesta
    if(clusters.empty()) {
      cvl::log::warning("cvl::clustering::follow() warning: no clusters found\n");
      return coords;
    }

    size_t nearIndex = 0;
    double nearDist  = DBL_MAX;

    // ciclo su tutti i cluster trovati
    for(size_t i=0; i<clusters.size(); ++i) {

      // mi calcolo la distanza tra il cluster vecchio e quelli nuovi
      double dist = cv::norm(coords - clusters[i].baricenter);

      // mi prendo il più vicino a quello vecchio
      if(dist < nearDist) {
        nearDist  = dist;
        nearIndex = i;
      }

    }

    blobs = clusters[nearIndex];

    blobs.finalize();

    return clusters[nearIndex].baricenter;

  }

} /* namespace cvl::clustering */


#endif /* _H_CVL_CLUSTERING_H_ */
