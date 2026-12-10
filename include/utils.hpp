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

#ifndef _H_CVL_UTILS_H_
#define _H_CVL_UTILS_H_

#ifndef _H_CVL_H_
  #error "Do not include this header directly; include <cvl/cvl.hpp> instead."
#endif

#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <cerrno>
#include <cstdarg>
#include <cctype>
#include <cmath>
#include <climits>
#include <cfloat>

#include <string>
#include <vector>
#include <sstream>
#include <algorithm>
#include <functional>
#include <random>
#include <filesystem>

#include <unistd.h>    // getuid
#include <pwd.h>       // getpwuid

#ifndef LINE_MAX
  #define LINE_MAX 2048
#endif

//*****************************************************************************
// namespace cvl
//*****************************************************************************
// Self-contained replacements for the few helpers that used to come from the
// external MPL library, so that CVL has no dependency on it.
namespace cvl {

  //*****************************************************************************
  // namespace log
  //*****************************************************************************
  // Minimal logging used across CVL.
  namespace log {

    //*****************************************************************************
    // warning
    //*****************************************************************************
    // Print a message to stderr.
    inline void warning(const char * format, ...) {

      va_list ap;
      va_start(ap, format);
      vfprintf(stderr, format, ap);
      va_end(ap);

      fflush(stderr);

    }

    //*****************************************************************************
    // error
    //*****************************************************************************
    // Print a message to stderr and abort the program.
    [[noreturn]] inline void error(const char * format, ...) {

      va_list ap;
      va_start(ap, format);
      vfprintf(stderr, format, ap);
      va_end(ap);

      fflush(stderr);

      abort();

    }

  } /* namespace log */


  //*****************************************************************************
  // namespace io
  //*****************************************************************************
  // Path and file helpers.
  namespace io {

    //*****************************************************************************
    // namespace utils
    //*****************************************************************************
    namespace utils {

      //*****************************************************************************
      // resolveBasicPath
      //*****************************************************************************
      // Expand ~, relative and absolute paths.
      inline std::string resolveBasicPath(const char * srcPath) {

        // absolute path
        if(srcPath[0] == '/') return srcPath;

        // home (~ oppure ~/...)
        if(srcPath[0] == '~') {

          // la forma '~utente' non è supportata: prima veniva silenziosamente
          // troncata alla sola home dell'utente corrente
          if(srcPath[1] != '\0' && srcPath[1] != '/')
            cvl::log::error("cvl::io::resolveBasicPath() error: '~user' paths are not supported: '%s'\n", srcPath);

          struct passwd * pw = getpwuid(getuid());

          if(!pw)
            cvl::log::error("cvl::io::resolveBasicPath() error: cannot resolve the home directory: %s\n", strerror(errno));

          return std::string(pw->pw_dir) + (srcPath + 1);

        }

        // relative path
        std::error_code ec;

        std::filesystem::path cwd = std::filesystem::current_path(ec);

        if(ec)
          cvl::log::error("cvl::io::resolveBasicPath() error: cannot get the current directory: %s\n", ec.message().c_str());

        return (cwd / srcPath).string();

      }

      //*****************************************************************************
      // skipWhite
      //*****************************************************************************
      // First non-whitespace char, or nullptr if none.
      inline const char * skipWhite(const std::string & line) {

        for(size_t i=0; i<line.length(); ++i)
          if(!isspace((unsigned char)line[i])) return &line[i];

        return nullptr;

      }

    } /* namespace utils */

    //*****************************************************************************
    // expandPath
    //*****************************************************************************
    // Expand and normalize a path in place.
    inline void expandPath(std::string & path) {

      namespace fs = std::filesystem;

      std::string resolved = utils::resolveBasicPath(path.c_str());

      // canonicalizza risolvendo i symlink sul prefisso esistente; se fallisce
      // (es. permessi) ripiega sulla normalizzazione puramente lessicale
      std::error_code ec;

      fs::path canonical = fs::weakly_canonical(resolved, ec);

      path = (ec ? fs::path(resolved).lexically_normal() : canonical).string();

      // niente slash finale (tranne la radice), come faceva realpath
      while(path.size() > 1 && path.back() == '/') path.pop_back();

    }

    //*****************************************************************************
    // expandPath
    //*****************************************************************************
    // Expand a path into a caller buffer of at least PATH_MAX bytes.
    inline void expandPath(const char * srcPath, char * destPath) {

      // destPath è un buffer del chiamante grande almeno PATH_MAX:
      // la copia va verificata, altrimenti un path troppo lungo lo corrompe
      std::string path(srcPath);

      expandPath(path);

      if(path.size() >= PATH_MAX)
        cvl::log::error("cvl::io::expandPath() error: the path is longer than PATH_MAX (%d)\n", PATH_MAX);

      memcpy(destPath, path.c_str(), path.size() + 1);

    }

    //*****************************************************************************
    // basename
    //*****************************************************************************
    // Return the file name without the directory part.
    inline std::string basename(const std::string & filename) {

      const char * p = strrchr(filename.c_str(), '/');

      if(p) return std::string(p + 1);
      else  return filename;

    }

    //*****************************************************************************
    // subdirName
    //*****************************************************************************
    // Name of the directory containing the file.
    inline std::string subdirName(const std::string & filePath) {

      size_t slash = filePath.find_last_of('/');

      // nessuna directory nel path, oppure file nella radice
      if(slash == std::string::npos || slash == 0) return "";

      // la directory può essere il primo componente del path ("a/b.png" -> "a"):
      // in quel caso find_last_of ritorna npos e si parte dall'inizio
      size_t from = filePath.find_last_of('/', slash - 1);

      size_t start = (from == std::string::npos) ? 0 : from + 1;

      return filePath.substr(start, slash - start);

    }

    //*****************************************************************************
    // isToSkip
    //*****************************************************************************
    // True for empty, whitespace-only or comment (#) lines.
    inline bool isToSkip(const std::string & line) {

      const char * ptr = utils::skipWhite(line);

      // empty or whitespace-only line
      if(ptr == nullptr) return true;

      // comment line
      if(*ptr == '#') return true;

      return false;

    }

    //*****************************************************************************
    // open
    //*****************************************************************************
    // Open a file after expanding its path, aborting on failure.
    inline FILE * open(const char * filepath, const char * mode) {

      char absolutePath[PATH_MAX];

      expandPath(filepath, absolutePath);

      FILE * file = fopen(absolutePath, mode);

      if(file == NULL) {
        cvl::log::error("cvl::io::open() error: cannot open the file '%s': %s\n", absolutePath, strerror(errno));
      }

      return file;

    }

    //*****************************************************************************
    // open
    //*****************************************************************************
    // Overload taking std::string arguments.
    inline FILE * open(const std::string & filepath, const std::string & mode) {
      return open(filepath.c_str(), mode.c_str());
    }

    //*****************************************************************************
    // close
    //*****************************************************************************
    // Close a file opened with open(), ignoring NULL.
    inline void close(FILE * file) {
      if(file != NULL) fclose(file);
    }

  } /* namespace io */




  //*****************************************************************************
  // class loader_t
  //*****************************************************************************
  // Read selected columns from a text file.
  class loader_t {

  public:

    //*****************************************************************************
    // class data_t
    //*****************************************************************************
    // The values read from a single line.
    class data_t {

    public:

      std::string line;

      //*****************************************************************************
      // add
      //*****************************************************************************
      // Append a value.
      void add(const std::string & argument) { arguments.push_back(argument); }

      //*****************************************************************************
      // size
      //*****************************************************************************
      // Return the number of values.
      size_t size() const { return arguments.size(); }

      //*****************************************************************************
      // get
      //*****************************************************************************
      // Return the value at index converted to T.
      template <typename T>
      T get(size_t index) const {

        if(index >= arguments.size()) {
          cvl::log::error("cvl::loader_t::data_t::get() error: argument %zu does not exist\n", index);
        }

        std::stringstream iss(arguments[index]);

        T value;

        iss >> value;

        return value;

      }

    private:

      std::vector<std::string> arguments;

    }; /* class data_t */

    //*****************************************************************************
    // operator ()
    //*****************************************************************************
    // Read the file and call fillerFun on every data line.
    void operator () (const std::string & inputFile, const std::string & columnsToRead, std::function<void(const loader_t::data_t & arguments)> fillerFun = nullptr) {

      if(!fillerFun) fillerFun = [this](const loader_t::data_t & arguments) { filler(arguments); };

      std::vector<int> columns;

      getColsToRead(columnsToRead, columns);

      // senza questo check una lista vuota manda columns[colIndex] out-of-bounds
      if(columns.empty()) {
        cvl::log::error("cvl::loader_t::operator() error: no columns to read in '%s'\n", columnsToRead.c_str());
      }

      // il parser legge i token in un solo passaggio: le colonne devono
      // essere valide (>= 1) e in ordine strettamente crescente
      if(columns[0] < 0) {
        cvl::log::error("cvl::loader_t::operator() error: column indices must be >= 1 ('%s')\n", columnsToRead.c_str());
      }

      for(size_t i=1; i<columns.size(); ++i) {
        if(columns[i] <= columns[i-1]) {
          cvl::log::error("cvl::loader_t::operator() error: the column list must be strictly increasing ('%s')\n", columnsToRead.c_str());
        }
      }

      FILE * input = io::open(inputFile, "r");

      char line[LINE_MAX];

      char arg[LINE_MAX];

      while(fgets(line, LINE_MAX, input)) {

        if(io::isToSkip(line)) continue;

        int read     = 0;
        int colIndex = 0;

        loader_t::data_t arguments;

        arguments.line = line;

        int status = 0;
        int offset = 0;

        char * data = line;

        do {

          // arg è grande quanto line (LINE_MAX): un token non può superarlo
          // cppcheck-suppress invalidscanf
          status = sscanf(data, "%s%n", arg, &offset);

          // no more tokens on this line: stop without touching stale data
          if(status != 1) break;

          data += offset;

          if(read != columns[(size_t)colIndex]) { ++read; continue; }

          arguments.add(arg);

          if(read == columns.back()) { break; }

          ++colIndex;
          ++read;

        } while(status != EOF);

        // ogni colonna richiesta deve essere stata letta davvero
        if(arguments.size() != columns.size()) { cvl::log::error("cvl::loader_t::operator() error: wrong number of columns in '%s'\n", inputFile.c_str()); }

        fillerFun(arguments);

      }

      io::close(input);

    }

    //*****************************************************************************
    // operator ()
    //*****************************************************************************
    // Bind a member function of a container by reference.
    template <typename T>
    void operator () (const std::string & inputFile, const std::string & columnsToRead, T & container, void(T::*fillerFun)(const loader_t::data_t & arguments)) {
      (*this)(inputFile, columnsToRead, [&container, fillerFun](const loader_t::data_t & arguments) { (container.*fillerFun)(arguments); });
    }

    //*****************************************************************************
    // operator ()
    //*****************************************************************************
    // Bind a member function of a container by pointer.
    template <typename T>
    void operator () (const std::string & inputFile, const std::string & columnsToRead, T * container, void(T::*fillerFun)(const loader_t::data_t & arguments)) {
      (*this)(inputFile, columnsToRead, [container, fillerFun](const loader_t::data_t & arguments) { (container->*fillerFun)(arguments); });
    }

  protected:

    //*****************************************************************************
    // filler
    //*****************************************************************************
    // Default callback, does nothing: override it in derived classes.
    virtual void filler(const loader_t::data_t & /* arguments */) { }

  private:

    //*****************************************************************************
    // getColsToRead
    //*****************************************************************************
    // Parse the 1-based column list into 0-based indices.
    static void getColsToRead(const std::string & colsFormat, std::vector<int> & columns) {

      std::stringstream iss(colsFormat);

      int value;

      while(iss >> value) {
        columns.push_back(value-1);
      }

    }

  }; /* class loader_t */

  //*****************************************************************************
  // data_t::get
  //*****************************************************************************
  // Specialization returning the raw string.
  template <>
  inline std::string loader_t::data_t::get(size_t index) const {

    if(index >= arguments.size()) {
      cvl::log::error("cvl::loader_t::data_t::get() error: argument %zu does not exist\n", index);
    }

    return arguments[index];

  }


  //*****************************************************************************
  // namespace utils
  //*****************************************************************************
  // Numeric / string / clustering helpers.
  namespace utils {

    //*****************************************************************************
    // rng
    //*****************************************************************************
    // Shared, seeded pseudo-random generator.
    // Single Mersenne-Twister engine seeded once from std::random_device,
    // shared by every random helper in the library (colors::getRandom,
    // getRandomColor, ...) so there is one generator instead of several
    // unseeded ones.
    inline std::mt19937 & rng() {
      static std::mt19937 engine(std::random_device{}());
      return engine;
    }

    //*****************************************************************************
    // median
    //*****************************************************************************
    // Median of a container, optionally with the standard deviation around it.
    template <typename T>
    double median(const T & _set, double * stddev = NULL) {

      if(_set.size() == 0) {
        cvl::log::error("cvl::utils::median() error: the set is empty\n");
      }

      T set = _set;

      std::size_t halfSize = set.size() / 2;

      // partial selection (O(n)) is enough to locate the median element(s),
      // no need to fully sort the container
      std::nth_element(set.begin(), set.begin() + (std::ptrdiff_t)halfSize, set.end());

      double median = 0;

      if((set.size() % 2) != 0) {
        median = set[halfSize];
      } else {
        // for an even count the lower median is the max of the left partition
        double upper = set[halfSize];
        double lower = *std::max_element(set.begin(), set.begin() + (std::ptrdiff_t)halfSize);
        median = (lower + upper) * 0.5;
      }

      if(stddev != NULL) {

        if(set.size() < 2) {

          *stddev = 0;

        } else {

          double sum = 0;

          for(auto value=set.begin(); value!=set.end(); value++)
            sum += (*value - median) * (*value - median);

          *stddev = sqrt(sum / (double)(set.size()-1));

        }

      }

      return median;

    }

    //*****************************************************************************
    // defaultDistanceOp
    //*****************************************************************************
    // Euclidean norm of the difference.
    constexpr auto defaultDistanceOp = [](auto const & a, auto const & b) { return cv::norm(a - b); };

    //*****************************************************************************
    // medianFirstNNDistance
    //*****************************************************************************
    // Median of the first nearest-neighbor distances.
    template <typename T, typename Op = decltype(defaultDistanceOp)>
    double medianFirstNNDistance(const T & data, Op op = defaultDistanceOp) {

      std::vector<float> minDist(data.size(), FLT_MAX);

      for(std::size_t i=0; i<data.size(); ++i) {

        for(std::size_t j=i+1; j<data.size(); ++j) {

          double dist = op(data[i], data[j]);

          if(dist < minDist[i]) minDist[i] = (float)dist;
          if(dist < minDist[j]) minDist[j] = (float)dist;

        }

      }

      return median(minDist);

    }

    //*****************************************************************************
    // class grid_t
    //*****************************************************************************
    // Uniform spatial grid over a set of 2D points, used to look for the
    // neighbors of a point without scanning the whole set.
    template <typename P>
    class grid_t {

    public:

      //*****************************************************************************
      // grid_t
      //*****************************************************************************
      // Build the grid. minCellSize is a lower bound on the side of a cell: the
      // side actually used is the larger between it and the one that puts about
      // one point in each cell.
      grid_t(const std::vector<cv::Point_<P>> & _points, double minCellSize = 0) : points(_points) {

        if(points.empty()) return;

        double xMax = points[0].x, yMax = points[0].y;

        xMin = points[0].x; yMin = points[0].y;

        for(std::size_t i=1; i<points.size(); ++i) {
          if(points[i].x < xMin) xMin = points[i].x;
          if(points[i].x > xMax) xMax = points[i].x;
          if(points[i].y < yMin) yMin = points[i].y;
          if(points[i].y > yMax) yMax = points[i].y;
        }

        double width = xMax - xMin, height = yMax - yMin;

        // circa un punto per cella; se i punti sono allineati l'area è nulla e
        // uso il lato più lungo
        cellSize = std::sqrt(width * height / (double)points.size());

        if(!(cellSize > 0)) cellSize = std::max(width, height) / (double)points.size();

        if(minCellSize > cellSize) cellSize = minCellSize;

        // punti tutti coincidenti, oppure lato minimo o coordinate non finiti:
        // una cella sola
        if(!(cellSize > 0) || !std::isfinite(cellSize)) cellSize = std::max(width, height);

        if(!(cellSize > 0) || !std::isfinite(cellSize)) cellSize = 1;

        cols = toCell(width  / cellSize, INT_MAX - 1) + 1;
        rows = toCell(height / cellSize, INT_MAX - 1) + 1;

        // una griglia più grande di qualche cella per punto sarebbe solo memoria
        // sprecata: può succedere solo con punti allineati o quasi
        while((double)cols * (double)rows > 4.0 * (double)points.size() + 64.0) {
          cellSize *= 2;
          cols = toCell(width  / cellSize, INT_MAX - 1) + 1;
          rows = toCell(height / cellSize, INT_MAX - 1) + 1;
        }

        // i punti di ogni cella sono contigui in items, in ordine di indice:
        // quelli della cella c stanno in [cellStart[c], cellStart[c+1])
        cellStart.assign((std::size_t)cols * (std::size_t)rows + 1, 0);

        for(std::size_t i=0; i<points.size(); ++i)
          ++cellStart[cellOf(points[i]) + 1];

        for(std::size_t c=1; c<cellStart.size(); ++c)
          cellStart[c] += cellStart[c-1];

        std::vector<std::size_t> next(cellStart.begin(), cellStart.end()-1);

        items.resize(points.size());

        for(std::size_t i=0; i<points.size(); ++i)
          items[next[cellOf(points[i])]++] = i;

      }

      //*****************************************************************************
      // nearestDistance
      //*****************************************************************************
      // Distance between the point of the given index and its nearest neighbor
      // (FLT_MAX if the set has no other point).
      double nearestDistance(std::size_t index) const {

        const cv::Point_<P> & point = points[index];

        int cx = col(point.x), cy = row(point.y);

        double best = FLT_MAX;

        // guardo le celle ad anelli quadrati sempre più larghi: finito l'anello
        // ring, ogni punto non ancora visto dista almeno ring * cellSize
        for(int ring=0; ring<std::max(cols, rows); ++ring) {

          int x0 = cx - ring, x1 = cx + ring, y0 = cy - ring, y1 = cy + ring;

          for(int y=std::max(y0, 0); y<=std::min(y1, rows-1); ++y) {

            // delle righe interne all'anello servono solo le due celle ai lati
            int step = (y == y0 || y == y1) ? 1 : (x1 - x0);

            if(step < 1) step = 1;

            for(int x=x0; x<=x1; x+=step) {

              if(x < 0 || x >= cols) continue;

              std::size_t cell = (std::size_t)y * (std::size_t)cols + (std::size_t)x;

              for(std::size_t k=cellStart[cell]; k<cellStart[cell+1]; ++k) {

                if(items[k] == index) continue;

                double dist = cv::norm(point - points[items[k]]);

                if(dist < best) best = dist;

              }

            }

          }

          if(best <= (double)ring * cellSize) break;

        }

        return best;

      }

      //*****************************************************************************
      // neighbors
      //*****************************************************************************
      // Append to found the indexes of the points within maxDist from the point of
      // the given index and for which keep(index) is true. Cell by cell, so the
      // indexes are not sorted.
      template <typename Keep>
      void neighbors(std::size_t index, double maxDist, std::vector<std::size_t> & found, Keep keep) const {

        const cv::Point_<P> & point = points[index];

        int x0 = col(point.x - maxDist), x1 = col(point.x + maxDist);
        int y0 = row(point.y - maxDist), y1 = row(point.y + maxDist);

        for(int y=y0; y<=y1; ++y) {

          for(int x=x0; x<=x1; ++x) {

            std::size_t cell = (std::size_t)y * (std::size_t)cols + (std::size_t)x;

            for(std::size_t k=cellStart[cell]; k<cellStart[cell+1]; ++k) {

              if(!keep(items[k])) continue;

              if(cv::norm(point - points[items[k]]) <= maxDist) found.push_back(items[k]);

            }

          }

        }

      }

    private:

      //*****************************************************************************
      // toCell
      //*****************************************************************************
      // Cell index of a coordinate already divided by the cell size, clamped to
      // [0, last] (also when it is not finite).
      static int toCell(double value, int last) {

        if(!(value > 0)) return 0;

        if(value >= (double)last) return last;

        return (int)value;

      }

      int col(double x) const { return toCell((x - xMin) / cellSize, cols - 1); }
      int row(double y) const { return toCell((y - yMin) / cellSize, rows - 1); }

      std::size_t cellOf(const cv::Point_<P> & point) const {
        return (std::size_t)row(point.y) * (std::size_t)cols + (std::size_t)col(point.x);
      }

      const std::vector<cv::Point_<P>> & points;

      double xMin = 0, yMin = 0;

      double cellSize = 1;

      int cols = 1, rows = 1;

      std::vector<std::size_t> cellStart = std::vector<std::size_t>(2, 0);

      std::vector<std::size_t> items;

    }; /* class grid_t */

    //*****************************************************************************
    // medianFirstNNDistance
    //*****************************************************************************
    // Overload for 2D points with the Euclidean distance: same result as the
    // generic version, but the nearest neighbors are looked for on a grid
    // instead of comparing every pair of points.
    template <typename P>
    double medianFirstNNDistance(const std::vector<cv::Point_<P>> & data) {

      grid_t<P> grid(data);

      std::vector<float> minDist(data.size(), FLT_MAX);

      for(std::size_t i=0; i<data.size(); ++i)
        minDist[i] = (float)grid.nearestDistance(i);

      return median(minDist);

    }

    //*****************************************************************************
    // connectedComponents
    //*****************************************************************************
    // Cluster by distance threshold.
    template <typename T, typename Op = decltype(defaultDistanceOp)>
    void connectedComponents(const T & data, double maxDist, std::vector<std::vector<std::size_t>> & clusters, int minClusterSize = 0, Op op = defaultDistanceOp) {

      // un valore negativo, castato a size_t nel confronto, scarterebbe tutti i cluster
      if(minClusterSize < 0) minClusterSize = 0;

      clusters.clear();

      std::vector<bool> isTaken(data.size(), false);

      for(std::size_t i=0; i<data.size(); ++i) {

        if(!isTaken[i]) {

          isTaken[i] = true;

          std::vector<std::size_t> tmpCluster;

          tmpCluster.push_back(i);

          for(std::size_t j=0; j<tmpCluster.size(); ++j) {

            for(std::size_t k=0; k<data.size(); ++k) {

              if(!isTaken[k]) {

                double dist = op(data[tmpCluster[j]], data[k]);

                if(dist <= maxDist) {
                  isTaken[k] = true;
                  tmpCluster.push_back(k);
                }

              }

            }

          }

          if(tmpCluster.size() >= (std::size_t) minClusterSize)
            clusters.push_back(tmpCluster);

        }

      }

    }

    //*****************************************************************************
    // connectedComponents
    //*****************************************************************************
    // Overload for 2D points with the Euclidean distance: same clusters, in the
    // same order, as the generic version, but the neighbors are looked for on a
    // grid instead of comparing every pair of points.
    template <typename P>
    void connectedComponents(const std::vector<cv::Point_<P>> & data, double maxDist, std::vector<std::vector<std::size_t>> & clusters, int minClusterSize = 0) {

      if(minClusterSize < 0) minClusterSize = 0;

      clusters.clear();

      grid_t<P> grid(data, maxDist);

      std::vector<bool> isTaken(data.size(), false);

      for(std::size_t i=0; i<data.size(); ++i) {

        if(!isTaken[i]) {

          isTaken[i] = true;

          std::vector<std::size_t> tmpCluster;

          tmpCluster.push_back(i);

          for(std::size_t j=0; j<tmpCluster.size(); ++j) {

            std::size_t first = tmpCluster.size();

            grid.neighbors(tmpCluster[j], maxDist, tmpCluster, [&isTaken](std::size_t k) { return !isTaken[k]; });

            // la versione generica aggiunge i vicini in ordine di indice
            std::sort(tmpCluster.begin() + (std::ptrdiff_t)first, tmpCluster.end());

            for(std::size_t k=first; k<tmpCluster.size(); ++k)
              isTaken[tmpCluster[k]] = true;

          }

          if(tmpCluster.size() >= (std::size_t) minClusterSize)
            clusters.push_back(tmpCluster);

        }

      }

    }

    //*****************************************************************************
    // connectedComponentsMedianFirstNN
    //*****************************************************************************
    // Cluster using the median first nearest-neighbor distance as threshold.
    template <typename T, typename Op = decltype(defaultDistanceOp)>
    void connectedComponentsMedianFirstNN(const T & data, std::vector<std::vector<std::size_t>> & clusters, double factor = 1.0, int minClusterSize = 0, Op op = defaultDistanceOp) {

      double NNDistance = medianFirstNNDistance(data, op);

      double maxDist = NNDistance * factor;

      connectedComponents(data, maxDist, clusters, minClusterSize, op);

    }

    //*****************************************************************************
    // connectedComponentsMedianFirstNN
    //*****************************************************************************
    // Overload for 2D points with the Euclidean distance (see the overloads of
    // medianFirstNNDistance and connectedComponents).
    template <typename P>
    void connectedComponentsMedianFirstNN(const std::vector<cv::Point_<P>> & data, std::vector<std::vector<std::size_t>> & clusters, double factor = 1.0, int minClusterSize = 0) {

      double NNDistance = medianFirstNNDistance(data);

      double maxDist = NNDistance * factor;

      connectedComponents(data, maxDist, clusters, minClusterSize);

    }

    //*****************************************************************************
    // itoa
    //*****************************************************************************
    // Integer to ascii.
    inline char * itoa(int value, char * result, int base = 10) {

      // check that the base is valid
      if(base < 2 || base > 36) {
        *result = '\0';
        return result;
      }

      char * ptr = result, * ptr1 = result, tmp_char;
      int tmp_value;

      do {
        tmp_value = value;
        value /= base;
        *ptr++ = "zyxwvutsrqponmlkjihgfedcba9876543210123456789abcdefghijklmnopqrstuvwxyz" [35 + (tmp_value - value * base)];
      } while(value);

      // apply negative sign
      if(tmp_value < 0) *ptr++ = '-';

      *ptr-- = '\0';

      while(ptr1 < ptr) {
        tmp_char = *ptr;
        *ptr-- = *ptr1;
        *ptr1++ = tmp_char;
      }

      return result;

    }

    //*****************************************************************************
    // decToHex
    //*****************************************************************************
    // Convert a decimal value (0-255) to a two-digit hex string.
    inline std::string decToHex(int n) {

      if(n < 0 || n > 255) {
        cvl::log::error("cvl::utils::decToHex() error: value %d out of range [0,255]\n", n);
      }

      char hexaDeciNum[2];

      int i = 0;

      while(n != 0) {

        int temp = n % 16;

        if(temp < 10) {
          hexaDeciNum[i] = (char)(temp + 48);
          i++;
        } else {
          hexaDeciNum[i] = (char)(temp + 55);
          i++;
        }

        n = n / 16;

      }

      std::string hexCode = "";

      if(i == 2) {
        hexCode.push_back(hexaDeciNum[1]);
        hexCode.push_back(hexaDeciNum[0]);
      } else if(i == 1) {
        hexCode.push_back(48);
        hexCode.push_back(hexaDeciNum[0]);
      } else if(i == 0)
        hexCode = "00";

      return hexCode;

    }

  } /* namespace utils */

} /* namespace cvl */

#endif /* _H_CVL_UTILS_H_ */
