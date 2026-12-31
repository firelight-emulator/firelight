#pragma once

#include <app/emulation/launch_options.hpp>
#include <string>

namespace firelight::cli {

enum class CliAction {
  RunGui,
  VerifyLaunch,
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
  bool exitOnClose = false;
  std::string startupRoute;
  std::string romPath;
  emulation::LaunchOptions launchOptions;

  int verifyFrames = 60;

  /// Empty uses the platform's default folders
  std::string configDir;
};

CliOptions parseCli(int argc, char **argv);

} // namespace firelight::cli
