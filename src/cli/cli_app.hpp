#pragma once

#include <string>

namespace firelight::cli {

enum class CliAction {
  RunGui,
  // TODO
  /// --help or --version printed its output, or parsing failed
  Exit,
};

// TODO
struct CliOptions {
  CliAction action = CliAction::RunGui;
  /// The process exit code when action is Exit
  int exitCode = 0;

  bool verbose = false;
  bool portable = false;

  /// Empty uses the platform's default folders
  std::string configDir;
};

// TODO
CliOptions parseCli(int argc, char **argv);

} // namespace firelight::cli
