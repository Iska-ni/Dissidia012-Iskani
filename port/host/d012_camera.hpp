#pragma once

// The right-stick camera in battle: the right stick turns the battle camera
// and changes its distance as the D-pad does, in proportion to the push, and
// R3 recentres it. See docs/port/right-stick-camera.md. MIT licence; see
// port/README.md.

#include <cstdint>

namespace portablekit {
class HleRegistrar;
}

namespace d012::input {
struct Pad;
}

namespace d012::camera {

// False with D012_NO_RIGHT_STICK_CAMERA=1: the game's own camera, untouched.
[[nodiscard]] bool enabled();
// Whether the mouse turns the camera (D012_NO_MOUSE_CAMERA=1: not), and the
// camera follow's dead zone in degrees each side (0: the game's follow), for
// the rules a replay's track records (d012_replay.cpp).
[[nodiscard]] bool mouse_enabled();
[[nodiscard]] float follow_degrees();
// Adds the mouse's motion since the last call to player 1's right stick,
// given as a pad sample's bytes 10 and 11: the push a camera update gets
// from it, sized by the local camera (d012_camera.cpp, "The mouse"). Once
// per camera update: the local camera calls it itself, and in a linked
// battle the link does before sending the pad. Nothing with
// D012_NO_MOUSE_CAMERA=1 (or without the right-stick camera).
void add_mouse(std::uint8_t &x, std::uint8_t &y);
// A linked battle's: the mouse's motion since the last frame into the pad
// this copy sends, as direct degrees while its free camera takes input, else
// as add_mouse's push of the right stick.
void send_mouse(input::Pad &mine);
// The direct degrees in an exchanged pad, for that player's camera (both
// copies give it both players'); cleared as a battle links.
void linked_mouse(int player, const input::Pad &pad);
void clear_linked_mouse();
// The pad-read wrapper that keeps the right stick and gives R3 its meaning.
// The camera's two overrides go in from this file's static initialiser.
void install(portablekit::HleRegistrar &hle);

} // namespace d012::camera
