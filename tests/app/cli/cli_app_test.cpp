#include "cli/cli_app.hpp"

#include <gtest/gtest.h>
#include <string>
#include <vector>

namespace firelight::cli {
namespace {

CliOptions parseArgs(std::vector<std::string> args) {
  std::vector<char *> argv;
  argv.reserve(args.size() + 1);
  for (auto &arg : args) {
    argv.push_back(arg.data());
  }

  argv.push_back(nullptr);
  return parseCli(static_cast<int>(args.size()), argv.data());
}

} // namespace

TEST(CliAppTest, NoArgsRunsGui) {
  const auto opts = parseArgs({"firelight"});
  EXPECT_EQ(opts.action, CliAction::RunGui);
  EXPECT_FALSE(opts.verbose);
  EXPECT_FALSE(opts.portable);
  EXPECT_FALSE(opts.fullscreen);
  EXPECT_FALSE(opts.windowed);
  EXPECT_TRUE(opts.configDir.empty());
  EXPECT_TRUE(opts.startupRoute.empty());
}

TEST(CliAppTest, VerboseFlag) {
  EXPECT_TRUE(parseArgs({"firelight", "--verbose"}).verbose);
  EXPECT_TRUE(parseArgs({"firelight", "-v"}).verbose);
}

TEST(CliAppTest, PortableFlag) {
  const auto opts = parseArgs({"firelight", "--portable"});
  EXPECT_EQ(opts.action, CliAction::RunGui);
  EXPECT_TRUE(opts.portable);
}

TEST(CliAppTest, ConfigDirOption) {
  const auto opts = parseArgs({"firelight", "--config-dir", "C:/tmp/fl"});
  EXPECT_EQ(opts.configDir, "C:/tmp/fl");
  EXPECT_EQ(opts.action, CliAction::RunGui);
}

TEST(CliAppTest, ConfigDirMayStartWithSlash) {
  const auto opts = parseArgs({"firelight", "--config-dir", "/tmp/fl"});
  EXPECT_EQ(opts.action, CliAction::RunGui);
  EXPECT_EQ(opts.configDir, "/tmp/fl");
}

TEST(CliAppTest, FullscreenFlag) {
  EXPECT_TRUE(parseArgs({"firelight", "--fullscreen"}).fullscreen);
  EXPECT_TRUE(parseArgs({"firelight", "-f"}).fullscreen);
}

TEST(CliAppTest, WindowedFlag) {
  const auto opts = parseArgs({"firelight", "--windowed"});
  EXPECT_EQ(opts.action, CliAction::RunGui);
  EXPECT_TRUE(opts.windowed);
  EXPECT_FALSE(opts.fullscreen);
}

TEST(CliAppTest, FullscreenAndWindowedConflict) {
  const auto opts = parseArgs({"firelight", "--fullscreen", "--windowed"});
  EXPECT_EQ(opts.action, CliAction::Exit);
  EXPECT_NE(opts.exitCode, 0);
}

TEST(CliAppTest, StartupRouteParses) {
  const auto opts = parseArgs({"firelight", "--route", "/settings/appearance"});
  EXPECT_EQ(opts.action, CliAction::RunGui);
  EXPECT_EQ(opts.startupRoute, "/settings/appearance");
}

TEST(CliAppTest, UnknownOptionExitsNonZero) {
  const auto opts = parseArgs({"firelight", "--does-not-exist"});
  EXPECT_EQ(opts.action, CliAction::Exit);
  EXPECT_NE(opts.exitCode, 0);
}

TEST(CliAppTest, UnexpectedArgumentExitsNonZero) {
  const auto opts = parseArgs({"firelight", "game.gba"});
  EXPECT_EQ(opts.action, CliAction::Exit);
  EXPECT_NE(opts.exitCode, 0);
}

TEST(CliAppTest, VersionExitsZero) {
  const auto opts = parseArgs({"firelight", "--version"});
  EXPECT_EQ(opts.action, CliAction::Exit);
  EXPECT_EQ(opts.exitCode, 0);
}

TEST(CliAppTest, HelpExitsZero) {
  const auto opts = parseArgs({"firelight", "--help"});
  EXPECT_EQ(opts.action, CliAction::Exit);
  EXPECT_EQ(opts.exitCode, 0);
}

} // namespace firelight::cli
