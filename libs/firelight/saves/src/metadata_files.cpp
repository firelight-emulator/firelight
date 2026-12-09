#include <firelight/saves/metadata_files.hpp>
#include <firelight/util/files.hpp>

#include <fstream>
#include <iterator>
#include <nlohmann/json.hpp>
#include <spdlog/spdlog.h>
#include <system_error>

namespace fs = std::filesystem;

namespace firelight::saves {
namespace {

// Reads a file as a JSON object, or nothing when it's missing, isn't JSON or isn't an object
std::optional<nlohmann::json> readObject(const fs::path &file) {
  if (std::error_code ec; !fs::exists(file, ec)) {
    return std::nullopt;
  }

  std::ifstream in(file, std::ios::binary);
  const std::string text{std::istreambuf_iterator(in), std::istreambuf_iterator<char>()};

  auto object = nlohmann::json::parse(text, nullptr, false);
  if (object.is_discarded() || !object.is_object()) {
    spdlog::warn("Ignoring metadata file {}: it isn't a JSON object", file.string());
    return std::nullopt;
  }

  return object;
}

// Copies a string field into value when it's there, and returns false when it has another type
bool readString(const nlohmann::json &object, const char *key, std::string &value) {
  const auto it = object.find(key);
  if (it == object.end()) {
    return true;
  }

  if (!it->is_string()) {
    return false;
  }

  value = it->get<std::string>();
  return true;
}

// Copies an integer field into value when it's there, and returns false when it has another type
bool readInteger(const nlohmann::json &object, const char *key, int64_t &value) {
  const auto it = object.find(key);
  if (it == object.end()) {
    return true;
  }

  if (!it->is_number_integer()) {
    return false;
  }

  value = it->get<int64_t>();
  return true;
}

// Copies a boolean field into value when it's there, and returns false when it has another type
bool readBoolean(const nlohmann::json &object, const char *key, bool &value) {
  const auto it = object.find(key);
  if (it == object.end()) {
    return true;
  }

  if (!it->is_boolean()) {
    return false;
  }

  value = it->get<bool>();
  return true;
}

// Writes a JSON object to a file and returns whether it worked
bool writeObject(const fs::path &file, const nlohmann::ordered_json &object) {
  const auto text = object.dump(2);
  return util::writeAtomic(file, text.data(), text.size());
}

} // namespace

std::optional<SaveMetadata> readSaveMetadata(const fs::path &file) {
  const auto object = readObject(file);
  if (!object) {
    return std::nullopt;
  }

  SaveMetadata metadata;
  const auto isValid = readString(*object, "uuid", metadata.uuid) && readString(*object, "md5", metadata.md5) &&
                       readInteger(*object, "createdAt", metadata.createdAt) &&
                       readInteger(*object, "modifiedAt", metadata.modifiedAt);

  if (!isValid) {
    spdlog::warn("Ignoring metadata file {}: a field has the wrong type", file.string());
    return std::nullopt;
  }

  return metadata;
}

bool writeSaveMetadata(const fs::path &file, const SaveMetadata &metadata) {
  return writeObject(file, {{"version", METADATA_VERSION},
                            {"uuid", metadata.uuid},
                            {"md5", metadata.md5},
                            {"createdAt", metadata.createdAt},
                            {"modifiedAt", metadata.modifiedAt}});
}

std::optional<PointMetadata> readPointMetadata(const fs::path &file) {
  const auto object = readObject(file);
  if (!object) {
    return std::nullopt;
  }

  PointMetadata metadata;
  const auto isValid = readString(*object, "uuid", metadata.uuid) && readString(*object, "md5", metadata.md5) &&
                       readBoolean(*object, "locked", metadata.locked) &&
                       readInteger(*object, "createdAt", metadata.createdAt) &&
                       readInteger(*object, "modifiedAt", metadata.modifiedAt);

  if (!isValid) {
    spdlog::warn("Ignoring metadata file {}: a field has the wrong type", file.string());
    return std::nullopt;
  }

  return metadata;
}

bool writePointMetadata(const fs::path &file, const PointMetadata &metadata) {
  return writeObject(file, {{"version", METADATA_VERSION},
                            {"uuid", metadata.uuid},
                            {"md5", metadata.md5},
                            {"locked", metadata.locked},
                            {"createdAt", metadata.createdAt},
                            {"modifiedAt", metadata.modifiedAt}});
}

} // namespace firelight::saves
