#pragma once

#include <cstdint>

namespace firelight::input {

inline constexpr unsigned RETROK_UNKNOWN = 0;
inline constexpr uint16_t RETROKMOD_SHIFT = 0x01;
inline constexpr uint16_t RETROKMOD_CTRL = 0x02;
inline constexpr uint16_t RETROKMOD_ALT = 0x04;
inline constexpr uint16_t RETROKMOD_META = 0x08;

unsigned retroKeyFor(int qtKey);

uint16_t retroModifiersFor(int qtModifiers);

} // namespace firelight::input
