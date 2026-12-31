#include "cli/cli_app.hpp"

#include <CLI11.hpp>

namespace firelight::cli {

namespace {
CLI::Option *addLaunchOptions(CLI::App &app, CliOptions &opts) {
  auto *rom =
      app.add_option("rom", opts.romPath, "Game to launch, adding it to the library if needed")->type_name("FILE");
  app.add_option("--save-slot", opts.launchOptions.saveSlot, "Save slot to use for the launched game, starting at 1")
      ->type_name("N")
      ->check(CLI::PositiveNumber)
      ->needs(rom);
  app.add_flag("--exit-on-close", opts.exitOnClose, "Quit Firelight when the launched game closes")->needs(rom);
  return rom;
}
} // namespace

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
  addLaunchOptions(app, opts);

  auto *verifyLaunch =
      app.add_subcommand("verify-launch", "Launch a game, close it after some frames, and report whether it worked");
  verifyLaunch->fallthrough();
  addLaunchOptions(*verifyLaunch, opts)->required();
  verifyLaunch->add_option("--frames", opts.verifyFrames, "How many frames to run")
      ->type_name("N")
      ->check(CLI::PositiveNumber)
      ->capture_default_str();

  try {
    app.parse(argc, argv);
  } catch (const CLI::ParseError &e) {
    opts.action = CliAction::Exit;
    opts.exitCode = app.exit(e);
    return opts;
  }

  if (verifyLaunch->parsed()) {
    opts.action = CliAction::VerifyLaunch;
  }

  return opts;
}

} // namespace firelight::cli
