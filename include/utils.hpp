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

          if(read != columns[colIndex]) { ++read; continue; }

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
      std::nth_element(set.begin(), set.begin() + halfSize, set.end());

      double median = 0;

      if((set.size() % 2) != 0) {
        median = set[halfSize];
      } else {
        // for an even count the lower median is the max of the left partition
        double upper = set[halfSize];
        double lower = *std::max_element(set.begin(), set.begin() + halfSize);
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

          if(dist < minDist[i]) minDist[i] = dist;
          if(dist < minDist[j]) minDist[j] = dist;

        }

      }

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
          hexaDeciNum[i] = temp + 48;
          i++;
        } else {
          hexaDeciNum[i] = temp + 55;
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
