#pragma once

// A disc mod's own code, compiled on the player's machine (d012_mod_code.cpp).
// MIT licence; see port/README.md.

#include <filesystem>

namespace portablekit::install {
class InstallerUi;
}

namespace d012::mod_code {

// Before the game starts, after the game's own code is ready: when a disc mod
// plays this start and has learned code that is not compiled yet, compiles it
// on the setup's screens (`ui`, or screens of its own when null). It never
// keeps the game from starting: failed or cancelled, the mod's code runs on
// the interpreter as before, and the next start tries again.
void prepare(portablekit::install::InstallerUi *ui);

} // namespace d012::mod_code
