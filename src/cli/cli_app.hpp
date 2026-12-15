#pragma once

#include <string>

namespace firelight::cli {

enum class CliAction {
  RunGui,
  // TODO
  /// --help or --version printed its output, or parsing failed
  Exit,
};

struct CliOptions {
  CliAction action = CliAction::RunGui;
  int exitCode = 0;

  bool verbose = false;
  bool portable = false;
  bool fullscreen = false;
  bool windowed = false;
  std::string startupRoute;

  /// Empty uses the platform's default folders
  std::string configDir;
};

CliOptions parseCli(int argc, char **argv);

} // namespace firelight::cli
