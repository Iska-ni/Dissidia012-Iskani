#pragma once

// Jecht timing: when to press for Jecht Rush's strong hits (docs/port/
// jecht-timing.md). See d012_jecht_timing.cpp. MIT licence; see
// port/README.md.

namespace portablekit {
class HleRegistrar;
}

namespace d012::jecht_timing {

// Wraps the game's pad read, which runs once per game update. Once.
void install(portablekit::HleRegistrar &hle);

} // namespace d012::jecht_timing
