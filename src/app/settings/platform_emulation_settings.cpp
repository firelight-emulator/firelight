#include "platform_emulation_settings.hpp"

#include <firelight/platforms/platform_id.hpp>

#include <string>

namespace firelight::settings {

namespace {

// Gambatte settings shared by Game Boy and Game Boy Color; only the category differs
std::vector<EmulationSetting> gambatteSettings(const std::string &category) {
  return {
      {.label = "Simulate LCD ghosting effects",
       .category = category,
       .key = "gambatte_mix_frames",
       .description = "Simple: 50/50 mix of current and previous frames\nLCD "
                      "Ghosting: Mimics natural LCD response times by combining "
                      "multiple buffered frames",
       .defaultValue = "disabled",
       .type = OPTIONS,
       .options = {{.label = "None", .value = "disabled"},
                   {.label = "Simple (Accurate)", .value = "mix"},
                   {.label = "Simple (Fast)", .value = "mix_fast"},
                   {.label = "LCD Ghosting (Accurate)", .value = "lcd_ghosting"},
                   {.label = "LCD Ghosting (Fast)", .value = "lcd_ghosting_fast"}}},
      {.label = "Allow opposing D-Pad directions",
       .category = category,
       .key = "gambatte_up_down_allowed",
       .description = "Allows pressing up and down or left and right at "
                      "the same time. Can cause glitches in some games.",
       .defaultValue = "disabled",
       .type = BOOLEAN,
       .trueStringValue = "enabled",
       .falseStringValue = "disabled"},
  };
}

std::vector<EmulationSetting> gameBoyColorSettings() {
  auto settings = gambatteSettings("Game Boy Color");
  settings.push_back({.label = "Color correction",
                      .category = "Color correction",
                      .key = "gambatte_gbc_color_correction",
                      .description = "Adjusts output colors to match the display of "
                                     "real Game Boy Color hardware.",
                      .defaultValue = "GBC only",
                      .type = BOOLEAN,
                      .trueStringValue = "GBC only",
                      .falseStringValue = "disabled"});
  settings.push_back({.label = "Color correction mode",
                      .category = "Color correction",
                      .key = "gambatte_gbc_color_correction_mode",
                      .description = "You can change this from Accurate to Fast if you are "
                                     "experiencing performance issues.\n\n"
                                     "Accurate: Produces colors identical to original hardware\n"
                                     "Fast: Darkens colors and reduces saturation",
                      .defaultValue = "accurate",
                      .type = OPTIONS,
                      .options = {{.label = "Accurate", .value = "accurate"}, {.label = "Fast", .value = "fast"}}});
  settings.push_back({.label = "Frontlight position",
                      .category = "Color correction",
                      .key = "gambatte_gbc_frontlight_position",
                      .description = "Simulates the physical response of the Game Boy Color LCD "
                                     "panel when illuminated from different angles.\n\n"
                                     "Central: Standard color reproduction\n"
                                     "Above screen: Increases brightness\n"
                                     "Below screen: Decreases brightness",
                      .defaultValue = "central",
                      .type = OPTIONS,
                      .options = {{.label = "Central", .value = "central"},
                                  {.label = "Above screen", .value = "above screen"},
                                  {.label = "Below screen", .value = "below screen"}}});
  return settings;
}

std::vector<EmulationSetting> nintendoDsSettings() {
  EmulationSetting screenGap{.label = "Screen gap",
                             .category = "Nintendo DS",
                             .key = "melonds_screen_gap",
                             .description = "Sets the number of pixels between the two screens.",
                             .defaultValue = "0",
                             .type = OPTIONS};
  for (int px = 0; px <= 99; ++px) {
    screenGap.options.push_back({.label = std::to_string(px) + "px", .value = std::to_string(px)});
  }
  return {screenGap};
}

} // namespace

const std::vector<EmulationSetting> &emulationSettingsForPlatform(const unsigned platformId) {
  switch (platformId) {
  case platforms::PLATFORM_ID_GAMEBOY: {
    static const auto GAME_BOY = gambatteSettings("Game Boy");
    return GAME_BOY;
  }
  case platforms::PLATFORM_ID_GAMEBOY_COLOR: {
    static const auto GAME_BOY_COLOR = gameBoyColorSettings();
    return GAME_BOY_COLOR;
  }
  case platforms::PLATFORM_ID_NINTENDO_DS: {
    static const auto NINTENDO_DS = nintendoDsSettings();
    return NINTENDO_DS;
  }
  default: {
    static const std::vector<EmulationSetting> NONE;
    return NONE;
  }
  }
}

} // namespace firelight::settings
