#include <firelight/input/gamepad_profile.hpp>
#include <firelight/input/gamepad_type.hpp>
#include <firelight/input/default_bindings.hpp>

#include <QtCore/qnamespace.h>
#include <gtest/gtest.h>

namespace firelight::input {

namespace {
const platforms::ControllerTypeId N64{"n64.pad"};
const BindTarget N64_A{platforms::ControlId{"a"}};

Binding pad(const GamepadInput input) { return Binding{.source = {.type = SourceType::Button, .code = input}}; }

const BindTarget N64_B{platforms::ControlId{"b"}};

std::vector<Binding> boundTo(const GamepadProfile &profile, const BindTarget &target, const std::string &game = {}) {
  const auto set = profile.effectiveBindings(N64, game);
  const auto it = set->find(target);
  return it == set->end() ? std::vector<Binding>{} : it->second;
}
} // namespace

TEST(GamepadProfileTest, UnchangedTargetsUseTheDefaults) {
  const GamepadProfile profile(1);
  EXPECT_EQ(boundTo(profile, N64_A), std::vector{pad(SouthFace)});
}

TEST(GamepadProfileTest, KeyboardProfileDefaultsToKeys) {
  GamepadProfile profile(1);
  profile.setIsKeyboardProfile(true);

  const auto bindings = boundTo(profile, N64_A);
  ASSERT_EQ(bindings.size(), 1u);
  EXPECT_EQ(bindings.front().source.type, SourceType::Key);
  EXPECT_EQ(bindings.front().source.code, Qt::Key_Z);
}

TEST(GamepadProfileTest, AnOverrideReplacesTheDefault) {
  GamepadProfile profile(1);
  profile.setBindings(N64, N64_A, {pad(EastFace)});

  EXPECT_EQ(boundTo(profile, N64_A), std::vector{pad(EastFace)});
  EXPECT_EQ(boundTo(profile, BindTarget{platforms::ControlId{"b"}}), std::vector{pad(WestFace)});
}

TEST(GamepadProfileTest, AnEmptyListLeavesTheTargetUnbound) {
  GamepadProfile profile(1);
  profile.setBindings(N64, N64_A, {});

  EXPECT_TRUE(boundTo(profile, N64_A).empty());
  EXPECT_TRUE(profile.getOverrides(N64).contains(N64_A));
}

TEST(GamepadProfileTest, ResetPutsTheDefaultBack) {
  GamepadProfile profile(1);
  profile.setBindings(N64, N64_A, {pad(EastFace)});
  profile.resetBinding(N64, N64_A);

  EXPECT_EQ(boundTo(profile, N64_A), std::vector{pad(SouthFace)});
  EXPECT_TRUE(profile.getAllOverrides().empty());
}

TEST(GamepadProfileTest, OverridesAreKeptPerControllerType) {
  GamepadProfile profile(1);
  profile.setBindings(N64, N64_A, {pad(EastFace)});

  const auto snes = profile.effectiveBindings(platforms::ControllerTypeId{"snes.pad"});
  EXPECT_EQ(snes->at(BindTarget{platforms::ControlId{"a"}}), std::vector{pad(EastFace)});
  EXPECT_TRUE(profile.getOverrides(platforms::ControllerTypeId{"snes.pad"}).empty());
}

TEST(GamepadProfileTest, AnEditMakesANewSetAndLeavesTheOldOneAlone) {
  GamepadProfile profile(1);
  const auto before = profile.effectiveBindings(N64);
  EXPECT_EQ(profile.effectiveBindings(N64), before);

  profile.setBindings(N64, N64_A, {pad(EastFace)});

  const auto after = profile.effectiveBindings(N64);
  EXPECT_NE(after, before);
  EXPECT_EQ(before->at(N64_A), std::vector{pad(SouthFace)});
}

TEST(GamepadProfileTest, EditsAreSentToTheSyncCallback) {
  GamepadProfile profile(1);
  std::vector<std::pair<std::string, BindingSet>> saved;
  profile.setBindingsSync([&](const platforms::ControllerTypeId &type, const BindingSet &overrides) {
    saved.emplace_back(type.value, overrides);
  });

  profile.setBindings(N64, N64_A, {pad(EastFace)});
  profile.resetBinding(N64, N64_A);
  profile.resetBinding(N64, N64_A);

  ASSERT_EQ(saved.size(), 2u);
  EXPECT_EQ(saved[0].first, "n64.pad");
  EXPECT_EQ(saved[0].second.at(N64_A), std::vector{pad(EastFace)});
  EXPECT_TRUE(saved[1].second.empty());
}

TEST(GamepadProfileTest, AGamesChangesGoOnTopOfTheProfile) {
  GamepadProfile profile(1);
  profile.setBindings(N64, N64_A, {pad(WestFace)});
  profile.setGameBindings("zelda", N64, N64_B, {pad(EastFace)});

  EXPECT_EQ(boundTo(profile, N64_A, "zelda"), std::vector{pad(WestFace)});
  EXPECT_EQ(boundTo(profile, N64_B, "zelda"), std::vector{pad(EastFace)});
  EXPECT_NE(boundTo(profile, N64_B), std::vector{pad(EastFace)});
  EXPECT_NE(boundTo(profile, N64_B, "mario"), std::vector{pad(EastFace)});
}

TEST(GamepadProfileTest, ResettingAGameBindingFallsBackToTheProfile) {
  GamepadProfile profile(1);
  profile.setBindings(N64, N64_A, {pad(WestFace)});
  profile.setGameBindings("zelda", N64, N64_A, {});
  EXPECT_TRUE(boundTo(profile, N64_A, "zelda").empty());

  profile.resetGameBinding("zelda", N64, N64_A);

  EXPECT_EQ(boundTo(profile, N64_A, "zelda"), std::vector{pad(WestFace)});
}

TEST(GamepadProfileTest, ChangingTheProfileReachesItsGames) {
  GamepadProfile profile(1);
  profile.setGameBindings("zelda", N64, N64_B, {pad(EastFace)});
  (void)profile.effectiveBindings(N64, "zelda");

  profile.setBindings(N64, N64_A, {pad(WestFace)});

  EXPECT_EQ(boundTo(profile, N64_A, "zelda"), std::vector{pad(WestFace)});
}

TEST(GamepadProfileTest, GamesWithChangesAreListed) {
  GamepadProfile profile(1);
  profile.setGameBindings("zelda", N64, N64_A, {pad(EastFace)});
  profile.setGameBindings("mario", N64, N64_A, {pad(EastFace)});
  profile.setGameBindings("mario", platforms::ControllerTypeId{"snes.pad"}, BindTarget{platforms::ControlId{"x"}}, {});

  EXPECT_EQ(profile.gamesWithOverrides(), (std::vector<std::string>{"mario", "zelda"}));

  profile.resetGameBinding("zelda", N64, N64_A);
  EXPECT_EQ(profile.gamesWithOverrides(), std::vector<std::string>{"mario"});
}

TEST(GamepadProfileTest, GameEditsAreSentToTheGameSyncCallback) {
  GamepadProfile profile(1);
  std::vector<std::tuple<std::string, std::string, BindingSet>> saved;
  profile.setGameBindingsSync(
      [&](const std::string &game, const platforms::ControllerTypeId &type, const BindingSet &overrides) {
        saved.emplace_back(game, type.value, overrides);
      });
  int profileSaves = 0;
  profile.setBindingsSync([&](const platforms::ControllerTypeId &, const BindingSet &) { ++profileSaves; });

  profile.setGameBindings("zelda", N64, N64_A, {pad(EastFace)});
  profile.resetGameBinding("zelda", N64, N64_A);
  profile.resetGameBinding("zelda", N64, N64_A);

  ASSERT_EQ(saved.size(), 2u);
  EXPECT_EQ(std::get<0>(saved[0]), "zelda");
  EXPECT_EQ(std::get<1>(saved[0]), "n64.pad");
  EXPECT_EQ(std::get<2>(saved[0]).at(N64_A), std::vector{pad(EastFace)});
  EXPECT_TRUE(std::get<2>(saved[1]).empty());
  EXPECT_EQ(profileSaves, 0);
}

TEST(GamepadProfileTest, Metadata) {
  GamepadProfile profile(7);
  EXPECT_EQ(profile.getId(), 7);

  profile.setName("My Profile");
  EXPECT_EQ(profile.getName(), "My Profile");

  profile.setIsKeyboardProfile(true);
  EXPECT_TRUE(profile.isKeyboardProfile());

  profile.setBuiltin(true);
  EXPECT_TRUE(profile.isBuiltin());

  profile.setBasedOnType(NINTENDO_NSO_N64);
  EXPECT_EQ(profile.getBasedOnType(), static_cast<int>(NINTENDO_NSO_N64));

  profile.setIcon("gamepad.png");
  EXPECT_EQ(profile.getIcon(), "gamepad.png");
}

}
