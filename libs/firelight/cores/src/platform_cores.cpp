#include <firelight/cores/platform_cores.hpp>

#include <firelight/platforms/platform_id.hpp>

namespace firelight {

std::string coreNameForPlatform(const int platformId) {
  switch (platformId) {
  case platforms::PLATFORM_ID_GAMEBOY:
  case platforms::PLATFORM_ID_GAMEBOY_COLOR:
    return "gambatte_libretro";
  case platforms::PLATFORM_ID_GAMEBOY_ADVANCE:
    return "mgba_libretro";
  case platforms::PLATFORM_ID_NES:
    return "fceumm_libretro";
  case platforms::PLATFORM_ID_SNES:
    return "snes9x_libretro";
  case platforms::PLATFORM_ID_N64:
    return "mupen64plus_next_libretro";
  case platforms::PLATFORM_ID_NINTENDO_DS:
    return "melondsds_libretro";
  case platforms::PLATFORM_ID_SG1000:
  case platforms::PLATFORM_ID_SEGA_GENESIS:
  case platforms::PLATFORM_ID_SEGA_GAMEGEAR:
  case platforms::PLATFORM_ID_SEGA_MASTER_SYSTEM:
    return "genesis_plus_gx_libretro";
  case platforms::PLATFORM_ID_PLAYSTATION_PORTABLE:
    return "ppsspp_libretro";
  case platforms::PLATFORM_ID_TURBOGRAFX16:
  case platforms::PLATFORM_ID_SUPERGRAFX:
    return "mednafen_supergrafx_libretro";
  case platforms::PLATFORM_ID_POKEMON_MINI:
    return "pokemini_libretro";
  case platforms::PLATFORM_ID_WONDERSWAN:
    return "mednafen_wswan_libretro";
  case platforms::PLATFORM_ID_NEOGEO_POCKET:
    return "mednafen_ngp_libretro";
  default:
    return "";
  }
}

} // namespace firelight
