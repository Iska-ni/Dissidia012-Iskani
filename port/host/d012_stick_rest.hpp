#pragma once

// A stick the battle reads as at rest, sent online as exactly at rest
// (docs/port/netcode-review.md, 4.3). With rollback, the other copy guesses
// this copy's input as its latest and goes back whenever the real input
// differs, byte for byte. A stick nudged a little past PortableKit's own dead
// zone moves nothing in the battle, yet its bytes change from frame to frame,
// and each change was a wrong guess. Sent as 0x80, the battle runs the same
// and the guess holds.
//
// Each test here is the one the battle's own readers make, so the battle
// cannot tell the difference:
// - the game's dead-zone routine (main 0x08872138, port/decomp/pad.c
//   pad_apply_dead_zone): each axis less 127.5, nothing within its dead zone
//   (the pad manager's +0x258, 100.0), and then no direction bits and a zero
//   vector;
// - the port's analog walk (pad_smooth_stick, the same file): the longer
//   axis's push, nothing up to D012_STICK_DEAD_ZONE (which both copies must
//   share);
// - the right-stick camera (d012_camera.cpp): each axis on its own, nothing
//   within the player's camera dead zone, which the other copy also uses for
//   this player's camera.
// The left stick rests only when the game's routine and the analog walk both
// read it as untouched; the right stick, axis by axis. MIT licence; see
// port/README.md.

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace d012::stick_rest {

inline constexpr std::uint8_t kCentre = 0x80u;

// A right-stick axis as the camera reads it: -1..1 past a per-axis dead zone
// (PortableKit centres the stick on 0x80 and pushes it 127 each way). The
// camera's own reading (d012_camera.cpp), so the two cannot differ.
inline float camera_axis(std::uint8_t raw, float zone) {
    const float value = std::clamp((static_cast<float>(raw) - 128.0f) / 127.0f, -1.0f, 1.0f);
    float magnitude = std::fabs(value);
    if (magnitude <= zone) return 0.0f;
    magnitude = std::min((magnitude - zone) / (1.0f - zone), 1.0f);
    return value < 0.0f ? -magnitude : magnitude;
}

// Whether the game's dead-zone routine gives this axis no direction (and so
// nothing in its vector): as main 0x08872138 tests it.
inline bool game_axis_rests(std::uint8_t raw, float game_dead_zone) {
    float v = static_cast<float>(raw) - 127.5f;
    if (!(v <= 0.0f)) return v - game_dead_zone < 0.0f;
    return !(v + game_dead_zone <= 0.0f);
}

// Whether the port's analog walk reads no push: as pad_smooth_stick measures
// one (the nub rests at 0x80, 128 steps below it and 127 above).
inline bool walk_rests(std::uint8_t x, std::uint8_t y, float dead_zone) {
    const float bx = static_cast<float>(x) - 128.0f, by = static_cast<float>(y) - 128.0f;
    const float fx = bx / (bx < 0.0f ? 128.0f : 127.0f), fy = by / (by < 0.0f ? 128.0f : 127.0f);
    const float reach = std::fmax(std::fabs(fx), std::fabs(fy));
    const float length = std::sqrt(fx * fx + fy * fy);
    return !(reach > dead_zone) || !(length > 0.0f);
}

struct Sticks {
    std::uint8_t lx = kCentre, ly = kCentre, rx = kCentre, ry = kCentre;
};

struct Zones {
    float walk = 0.1f;          // D012_STICK_DEAD_ZONE
    float game = 100.0f;        // the pad manager's, read from the game
    float camera = 0.18f;       // this player's camera dead zone
    bool camera_on = true;      // the right-stick camera (D012_NO_RIGHT_STICK_CAMERA)
};

// `s` with what the battle reads as at rest put exactly at rest.
inline Sticks rest(Sticks s, const Zones &z) {
    if (walk_rests(s.lx, s.ly, z.walk) && game_axis_rests(s.lx, z.game) && game_axis_rests(s.ly, z.game))
        s.lx = s.ly = kCentre;
    if (!z.camera_on) {
        s.rx = s.ry = kCentre;
    } else {
        if (camera_axis(s.rx, z.camera) == 0.0f) s.rx = kCentre;
        if (camera_axis(s.ry, z.camera) == 0.0f) s.ry = kCentre;
    }
    return s;
}

} // namespace d012::stick_rest
