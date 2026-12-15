#include "cli/cli_app.hpp"

#include <CLI11.hpp>

namespace firelight::cli {

CliOptions parseCli(int argc, char **argv) {
  CliOptions opts;

  CLI::App app{"Firelight - a libretro emulation frontend"};

  app.allow_windows_style_options(false);
  app.set_version_flag("--version", std::string("Firelight ") + FL_VERSION);

  auto *fullscreenFlag = app.add_flag("-f,--fullscreen", opts.fullscreen, "Start in fullscreen");
  app.add_flag("--windowed", opts.windowed, "Start windowed (overrides a saved fullscreen preference)")
      ->excludes(fullscreenFlag);
  app.add_flag("-v,--verbose", opts.verbose, "Enable debug logging");
  app.add_flag("--portable", opts.portable, "Store all data next to the executable");
  app.add_option("--route", opts.startupRoute, "Open this route on startup instead of /library")->type_name("PATH");
  app.add_option("--config-dir", opts.configDir, "Use this directory for all app data")->type_name("DIR");

  try {
    app.parse(argc, argv);
  } catch (const CLI::ParseError &e) {
    opts.action = CliAction::Exit;
    opts.exitCode = app.exit(e);
  }

  return opts;
}

} // namespace firelight::cli
