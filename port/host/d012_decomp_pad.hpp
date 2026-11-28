#pragma once

// What the port's analog walk (d012_decomp_pad.cpp) tells the camera: which
// walker the stick steers. See docs/port/analog-movement.md. MIT licence;
// see port/README.md.

#include "../decomp/pad_types.h"

#include <cstdint>

namespace d012::decomp {

// False with D012_NO_SMOOTH_STICK=1.
[[nodiscard]] bool smooth_stick_on();

// Whether battle fighters walk by the port's stick too, in the battle being
// fought or the next: the smooth stick on and Controls > Analog movement in
// battle as the battle began (D012_SMOOTH_STICK_BATTLE=0 or 1 sets it).
// Communication Mode battles go by each player's own choice instead.
[[nodiscard]] bool analog_in_battle();

// This copy's setting now (Controls > Analog movement in battle), for the next
// battle: what it sends as an online battle links.
[[nodiscard]] bool analog_battle_setting();

// The radial dead zone the walk starts past, a fraction of the nub's range
// (D012_STICK_DEAD_ZONE, default 0.1).
[[nodiscard]] float stick_dead_zone();

// Whether the last walk input of `walker` (battle 0x08B38A0C) took the
// port's stick: its pad walks on the stick and, for a battle fighter, the
// battle's analog walk is on for it. `stick` gets that stick, magnitude 0
// when it was inside the dead zone.
[[nodiscard]] bool analog_walker(std::uint32_t walker, PadAnalog *stick);

} // namespace d012::decomp
