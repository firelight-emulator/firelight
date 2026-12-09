#pragma once

#include <cstddef>
#include <filesystem>

namespace firelight::util {

/// Replaces the file at path with size bytes of data through a temp file and a rename, and returns false on any error
bool writeAtomic(const std::filesystem::path &path, const void *data, size_t size);

} // namespace firelight::util
