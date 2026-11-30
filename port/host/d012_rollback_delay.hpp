// The input delay of an online battle with rollback, by connection and device
// (docs/port/netcode-review.md, 4.5).
//
// With rollback, a frame whose input from the other copy has not come runs on a
// guess, and a wrong guess sends the game back to run those frames again before
// the next one is shown. Running a frame again costs about what the game's own
// frame costs: about 4 ms on a PC, 11-12 ms on the Steam Deck. The frames a
// guess covers are the input's trip less the input delay, so on a long
// connection with 1 frame of delay the Deck ran 2 or 3 frames again at once,
// a frame shown 25-36 ms late each time.
//
// So each copy tells the other how long it takes to run a frame again, and the
// leading copy lets a guess cover no more frames than the slower of the two can
// run again in kRedoBudgetMs, putting the rest of what the connection needs
// into the input delay. If either copy has rollback off, the delay covers the
// whole trip, as without rollback.
//
// How long this device takes is learned from its own online battles (the
// frames each ran again and the time they took, weighted by frames, the older
// ones counting for at most kKeepFrames) and kept in the data folder; until
// then it is a guess by platform.
//
// No game in here: port/tests/d012_tests.cpp checks it.
//
// MIT licence; see port/README.md.

#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <sstream>
#include <string>

namespace d012::rollback_delay {

// How long frames run again may hold up the next one shown: about 3/4 of a
// battle frame (33 ms).
constexpr double kRedoBudgetMs = 25.0;
// What older battles count for, in frames, once a new one is learned.
constexpr std::uint32_t kKeepFrames = 300u;
// A battle that ran fewer frames again than this teaches nothing.
constexpr std::uint64_t kLearnFrom = 5u;

struct RedoCost {
    double ms = 0.0;           // a frame run again
    std::uint32_t frames = 0;  // the frames it was learned from; 0: the platform's guess
};

// Before this device has run frames again in an online battle.
inline RedoCost platform_guess() {
#if defined(_WIN32) || defined(__APPLE__)
    return {5.0, 0u};
#else
    // The Steam Deck measured 11.3-12.4 ms; an Android phone is not measured.
    return {12.0, 0u};
#endif
}

// `cost` after a battle that ran `frames` frames again in `ms` in all.
inline RedoCost learn(RedoCost cost, double ms, std::uint64_t frames) {
    if (frames < kLearnFrom || !(ms > 0.0) || !std::isfinite(ms)) return cost;
    const double kept = cost.frames == 0u ? 0.0 : std::min<double>(cost.frames, kKeepFrames);
    const double total = kept + static_cast<double>(frames);
    RedoCost out;
    out.ms = (cost.ms * kept + ms) / total;
    out.frames = static_cast<std::uint32_t>(std::min(total, 1.0e9));
    return out;
}

// How many frames one go back may run again within `budget_ms`, at `ms` a
// frame: at least 1.
inline std::uint32_t frames_within(double ms, double budget_ms) {
    if (!(ms > 0.0) || !std::isfinite(ms)) return 64u;
    return static_cast<std::uint32_t>(std::clamp(std::floor(budget_ms / ms), 1.0, 64.0));
}

struct Choice {
    std::uint32_t delay = 1u;    // frames of input delay
    std::uint32_t covered = 0u;  // the frames of the trip a guess covers
};

// The input delay for a connection that needs `needed` frames without
// rollback, with each copy's rollback window (0: rollback off) and the time
// each takes to run a frame again.
inline Choice choose(std::uint32_t needed, std::uint32_t my_window, std::uint32_t their_window, double my_ms,
                     double their_ms, double budget_ms = kRedoBudgetMs) {
    if (my_window == 0u || their_window == 0u) return {needed, 0u};
    const std::uint32_t may = std::min({my_window, their_window, frames_within(my_ms, budget_ms),
                                        frames_within(their_ms, budget_ms)});
    Choice choice;
    choice.delay = needed > may ? needed - may : 1u;
    choice.covered = needed > choice.delay ? needed - choice.delay : 0u;
    return choice;
}

// The data folder's file: a line of words for whoever opens it, then
// "frames N" and "ms_each X".
inline std::string to_text(const RedoCost &cost) {
    char ms[32];
    std::snprintf(ms, sizeof ms, "%.2f", cost.ms);
    return "# How long this device takes to run a battle frame again in online battles with rollback, learned from "
           "its battles; the battle's input delay counts it. Delete this file to start again.\n"
           "frames " + std::to_string(cost.frames) + "\nms_each " + ms + "\n";
}

// What to_text wrote; nothing when it is not that.
inline std::optional<RedoCost> from_text(const std::string &text) {
    std::istringstream in(text);
    std::string line;
    std::optional<std::uint32_t> frames;
    std::optional<double> ms;
    while (std::getline(in, line)) {
        std::istringstream words(line);
        std::string key;
        if (!(words >> key) || key.front() == '#') continue;
        if (key == "frames") {
            unsigned long value = 0;
            if (words >> value) frames = static_cast<std::uint32_t>(std::min<unsigned long>(value, 1000000000ul));
        } else if (key == "ms_each") {
            double value = 0.0;
            if (words >> value && value > 0.0 && value < 1000.0) ms = value;
        }
    }
    if (!frames || !ms || *frames == 0u) return std::nullopt;
    return RedoCost{*ms, *frames};
}

}  // namespace d012::rollback_delay
