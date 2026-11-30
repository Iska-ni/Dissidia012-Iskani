#pragma once

// A moving left stick sent online in fewer steps (docs/port/netcode-review.md,
// 4.3, the second half). With rollback the other copy guesses this copy's
// input as its latest and goes back whenever the real input differs, byte for
// byte. On the Steam Deck in round 9 a player's left stick was about 80% of the
// wrong guesses: a thumb on the stick moves its bytes nearly every frame, even
// when the fighter's walk does not change.
//
// What the battle takes from the left stick (docs/port/analog-movement.md,
// sections 1 and 3):
// - the game's eight direction bits, each axis past 100 of 127.5 from the
//   centre (main 0x08872138; port/decomp/pad.c pad_apply_dead_zone). Its float
//   vector exists, but no battle code reads it;
// - with the player's analog walk, whether the stick is past the walk's dead
//   zone (D012_STICK_DEAD_ZONE) and the direction it points, as
//   pad_smooth_stick reads them. The walk has one speed: how far past the dead
//   zone the stick is pushed changes nothing.
// So a moving stick goes out as a fixed point for what the battle reads from
// it: the same bits, the same walk or no walk, and for an analog walker its
// angle rounded to one of `steps` directions (64: within 2.8 degrees). A
// player who walks in eight directions sends one of nine points, chosen by the
// bits alone. Each copy runs the bytes sent, so this cannot part two battles;
// it only changes which bytes go, and a thumb holding a direction sends the
// same bytes frame after frame.
//
// MIT licence; see port/README.md.

#include "d012_stick_rest.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>

namespace d012::stick_round {

// Directions a moving analog stick is rounded to, unless the battle's leading
// copy says otherwise (D012_NET_STICK_STEPS; 0 sends the stick as it is).
inline constexpr std::uint32_t kSteps = 64u;

// The game's eight-way bit for one axis, -1, 0 or +1, as main 0x08872138 sets
// it (the same tests as stick_rest::game_axis_rests).
inline int game_bit(std::uint8_t raw, float game_dead_zone) {
    const float v = static_cast<float>(raw) - 127.5f;
    if (!(v <= 0.0f)) return v - game_dead_zone < 0.0f ? 0 : 1;
    return v + game_dead_zone <= 0.0f ? -1 : 0;
}

// An axis as pad_smooth_stick reads it: the nub rests at 0x80, with 128 steps
// below it and 127 above, each side to its own end.
inline float axis_value(std::uint8_t raw) {
    const float b = static_cast<float>(raw) - 128.0f;
    return b / (b < 0.0f ? 128.0f : 127.0f);
}

inline std::uint8_t axis_byte(double value) {
    value = std::clamp(value, -1.0, 1.0);
    const double raw = 128.0 + value * (value < 0.0 ? 128.0 : 127.0);
    return static_cast<std::uint8_t>(std::clamp(std::lround(raw), 0l, 255l));
}

// The direction pad_smooth_stick gives these bytes, in radians.
inline double walk_angle(std::uint8_t x, std::uint8_t y) { return std::atan2(axis_value(y), axis_value(x)); }

struct Left {
    std::uint8_t x = stick_rest::kCentre, y = stick_rest::kCentre;
};

// The fixed point for a walking analog stick (`x`, `y`): its angle rounded to
// one of `steps` directions, at the furthest push on that ray the battle reads
// as the same bits and a walk (a fixed list, so the same direction and bits
// give the same bytes). Just off a diagonal a stick can have one axis's bit
// and not the other's, which the diagonal itself cannot carry: then the next
// nearest direction, within a step. None if no point fits.
inline std::optional<Left> analog_point(std::uint8_t x, std::uint8_t y, std::uint32_t steps, float walk_dead_zone,
                                        float game_dead_zone) {
    const int bx = game_bit(x, game_dead_zone), by = game_bit(y, game_dead_zone);
    constexpr double kTurn = 6.283185307179586;
    const double step = kTurn / static_cast<double>(steps);
    const double raw = walk_angle(x, y) / step;
    const double nearest = std::round(raw);
    const double other = raw >= nearest ? nearest + 1.0 : nearest - 1.0;
    for (const double index : {nearest, other}) {
        // The ray at that angle, out to the edge of the nub's square range.
        const double angle = index * step;
        const double ux = std::cos(angle), uy = std::sin(angle);
        const double edge = std::max(std::fabs(ux), std::fabs(uy));
        const double ex = ux / edge, ey = uy / edge;
        for (const double k : {1.0, 0.9, 0.8, 0.7, 0.6, 0.5, 0.4, 0.3, 0.2}) {
            const Left c{axis_byte(k * ex), axis_byte(k * ey)};
            if (game_bit(c.x, game_dead_zone) == bx && game_bit(c.y, game_dead_zone) == by &&
                !stick_rest::walk_rests(c.x, c.y, walk_dead_zone))
                return c;
        }
    }
    return std::nullopt;
}

// The left stick (`x`, `y`) as it goes out. `analog`: this player's fighter
// walks by the stick in this battle. A stick at rest, `steps` 0, or one no
// fixed point fits (none with the default dead zones) goes out as it is.
inline Left round_left(std::uint8_t x, std::uint8_t y, bool analog, std::uint32_t steps, float walk_dead_zone,
                       float game_dead_zone) {
    if (steps == 0u || (x == stick_rest::kCentre && y == stick_rest::kCentre)) return {x, y};
    if (!analog) {
        // Eight-way: only the bits count.
        const auto at = [](int bit) {
            return bit < 0 ? std::uint8_t{0x00} : bit > 0 ? std::uint8_t{0xFF} : stick_rest::kCentre;
        };
        return {at(game_bit(x, game_dead_zone)), at(game_bit(y, game_dead_zone))};
    }
    // Not walking: the bits alone move nothing an analog walker does, and
    // stick_rest sends such a stick at rest.
    if (stick_rest::walk_rests(x, y, walk_dead_zone)) return {x, y};
    if (const std::optional<Left> point = analog_point(x, y, steps, walk_dead_zone, game_dead_zone)) return *point;
    return {x, y};
}

} // namespace d012::stick_round
