#pragma once

// The game's Data Install, off: choosing it says it is not needed and stays on
// Extras, and an install already on the memory stick is left unread
// (d012_data_install.cpp, docs/port/data-install.md).
// MIT licence; see port/README.md.

#include "d012_hle.hpp"

namespace d012::data_install {

// Keeps the install's folder from the game (D012_DATA_INSTALL=1: does
// nothing). Choosing Data Install is handled by an override registered at
// start.
void install(portablekit::HleRegistrar &hle);

} // namespace d012::data_install
