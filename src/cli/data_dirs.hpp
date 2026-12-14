#pragma once

#include "cli/cli_app.hpp"

#include <QString>

namespace firelight::cli {

struct DataDirs {
  QString docsPath;
  QString appDataPath;
  QString romsPath;
  QString savesPath;
  QString coreSystemPath;
};

DataDirs resolveDataDirs(const CliOptions &opts);

} // namespace firelight::cli
