#include "firelight/util/files.hpp"

#include <fstream>
#include <system_error>

namespace fs = std::filesystem;

namespace firelight::util {

bool writeAtomic(const fs::path &path, const void *data, const size_t size) {
  const fs::path tmp = path.string() + ".tmp";
  {
    std::ofstream out(tmp, std::ios::binary);
    out.write(static_cast<const char *>(data), static_cast<std::streamsize>(size));
    out.close();
    if (out.fail()) {
      std::error_code ec;
      fs::remove(tmp, ec);
      return false;
    }
  }
  std::error_code ec;
  fs::rename(tmp, path, ec);
  if (ec) {
    std::error_code rmEc;
    fs::remove(tmp, rmEc);
    return false;
  }
  return true;
}

} // namespace firelight::util
