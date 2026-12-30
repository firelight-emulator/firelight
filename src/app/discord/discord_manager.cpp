#define DISCORDPP_IMPLEMENTATION

#include "discord_manager.hpp"

#include <firelight/platforms/platform_id.hpp>
#include <spdlog/spdlog.h>

namespace firelight::discord {

namespace {

// The large-image asset key uploaded to the Discord application for each platform.
// These are Discord asset names, so they don't always match the platform slug
std::string largeImageName(const int platformId) {
  switch (platformId) {
  case platforms::PLATFORM_ID_GAMEBOY:
    return "gb";
  case platforms::PLATFORM_ID_GAMEBOY_COLOR:
    return "gbc";
  case platforms::PLATFORM_ID_GAMEBOY_ADVANCE:
    return "gba";
  case platforms::PLATFORM_ID_NES:
    return "nes";
  case platforms::PLATFORM_ID_SNES:
    return "snes";
  case platforms::PLATFORM_ID_N64:
    return "n64";
  case platforms::PLATFORM_ID_NINTENDO_DS:
    return "ds";
  case platforms::PLATFORM_ID_SEGA_MASTER_SYSTEM:
    return "sms";
  case platforms::PLATFORM_ID_SEGA_GENESIS:
    return "gen";
  case platforms::PLATFORM_ID_SEGA_GAMEGEAR:
    return "gg";
  case platforms::PLATFORM_ID_PLAYSTATION_PORTABLE:
    return "psp";
  case platforms::PLATFORM_ID_TURBOGRAFX16:
    return "pce";
  case platforms::PLATFORM_ID_SUPERGRAFX:
    return "sgx";
  case platforms::PLATFORM_ID_WONDERSWAN:
    return "ws";
  case platforms::PLATFORM_ID_POKEMON_MINI:
    return "pkmn";
  case platforms::PLATFORM_ID_SG1000:
    return "sg";
  case platforms::PLATFORM_ID_NEOGEO_POCKET:
    return "ngp";
  default:
    return "firelight-logo-white";
  }
}

} // namespace


void DiscordManager::initialize() {
  m_client.SetApplicationId(1208162396921929739);
  m_client.AddLogCallback(
      [](const auto &message, auto severity) {
        switch (severity) {
        case discordpp::LoggingSeverity::Info:
          spdlog::info(message);
          break;
        case discordpp::LoggingSeverity::Warning:
          spdlog::warn(message);
          break;
        case discordpp::LoggingSeverity::Error:
          spdlog::error(message);
          break;
        case discordpp::LoggingSeverity::Verbose:
          spdlog::debug(message);
          break;
        default:
          spdlog::error(message);
        }
      },
      discordpp::LoggingSeverity::Warning);

  m_defaultActivity.SetDetails("Chilling in the menus");
  m_client.UpdateRichPresence(
      m_defaultActivity, [](const discordpp::ClientResult &result) {
        if (result.Successful()) {
          spdlog::info("Rich presence updated");
        } else {
          spdlog::error("Failed to update rich presence: {}", (int)result);
        }
      });
}
void DiscordManager::runCallbacks() { discordpp::RunCallbacks(); }
void DiscordManager::startGameActivity(const std::string &contentHash,
                                       const std::string &displayName,
                                       int platformId,
                                       const std::string &iconUrl) {
  discordpp::Activity activity;
  activity.SetType(discordpp::ActivityTypes::Playing);
  activity.SetDetails("Playing " + displayName);
  // activity.SetState(platforms::getPlatform(platformId)->name);

  discordpp::ActivityAssets assets;
  if (iconUrl.starts_with("http://") || iconUrl.starts_with("https://")) {
    assets.SetLargeImage(iconUrl);
  } else {
    assets.SetLargeImage(
        largeImageName(platformId));
  }

  //
  assets.SetLargeImage(largeImageName(platformId));
  assets.SetSmallImage("firelight-logo-white");
  activity.SetAssets(assets);

  m_client.UpdateRichPresence(
      activity, [](const discordpp::ClientResult &result) {
        if (result.Successful()) {
          spdlog::info("Rich presence updated");
        } else {
          spdlog::error("Failed to update rich presence: {}", (int)result);
        }
      });
}

void DiscordManager::clearActivity() {
  m_client.UpdateRichPresence(
      m_defaultActivity, [](const discordpp::ClientResult &result) {
        if (result.Successful()) {
          spdlog::info("Rich presence updated");
        } else {
          spdlog::error("Failed to update rich presence: {}", (int)result);
        }
      });
}
} // namespace firelight::discord