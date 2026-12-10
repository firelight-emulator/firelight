#pragma once

#include <firelight/platforms/control.hpp>

#include <vector>

namespace firelight::platforms::pads {

std::vector<Control> gameBoy();
std::vector<Control> gameBoyAdvance();
std::vector<Control> nes();
std::vector<Control> nesZapper();
std::vector<Control> snes();
std::vector<Control> snesMouse();
std::vector<Control> superScope();
std::vector<Control> nintendo64();
std::vector<Control> nintendoDs();
std::vector<Control> virtualBoy();
std::vector<Control> pokemonMini();
std::vector<Control> sg1000();
std::vector<Control> masterSystem();
std::vector<Control> lightPhaser();
std::vector<Control> gameGear();
std::vector<Control> genesis6Button();
std::vector<Control> genesisMouse();
std::vector<Control> menacer();
std::vector<Control> playStationDualShock();
std::vector<Control> playStationPortable();
std::vector<Control> pcEngine6Button();
std::vector<Control> wonderSwan();
std::vector<Control> neoGeoPocket();

} // namespace firelight::platforms::pads
