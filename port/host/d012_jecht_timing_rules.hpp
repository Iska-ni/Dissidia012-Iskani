#pragma once

// Jecht timing's rules: when a press during a hit gives the strong follow-up,
// when Square links an HP attack after two strong hits, and how a press
// compares with those windows. No game memory, so tested alone (d012_tests).
// MIT licence; see port/README.md.
// The facts are in docs/port/jecht-timing.md.
//
// How the game picks a follow-up: for a press, main 0x08848160 goes through
// the fighter's attack records in their order and asks battle 0x08AB81E0
// about each; that accepts an attack when an enabled combo entry (objx
// `comb`) has it as a stage right after the current attack and the current
// motion frame is in the stage's [min_frame, max_frame) (max_frame < 0: to
// the end). The first attack accepted comes out. So on a frame two windows
// share, the attack earlier in the records wins.

#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace d012::jecht_timing::rules {

inline constexpr std::uint16_t kNoAttack = 0xFFFFu;
// The motion clock counts 60 frames to a second of game time.
inline constexpr float kMsPerFrame = 1000.0f / 60.0f;

[[nodiscard]] inline float ms(float frames) { return frames * kMsPerFrame; }

// One stage of a combo entry: the attack, and the frames of the stage before
// it in which a press starts it.
struct Stage {
    std::uint16_t attack = kNoAttack;
    std::int16_t min_frame = 0;
    std::int16_t max_frame = -1;
};

struct Entry {
    bool enabled = true;
    std::vector<Stage> stages;
};

// A window, in frames of the current attack's motion: [begin, end).
struct Window {
    float begin = 0.0f;
    float end = 0.0f;
    friend bool operator==(const Window &, const Window &) = default;
};

// An attack's tier, from its name in the attack records: Jecht's hits are
// LOW, MIDDLE and HIGH (LAND_LOW_2, AIR_MIDDLE_3, LAND_HIGH_UP...).
enum Tier : int { kTierNone = 0, kTierLow = 1, kTierMiddle = 2, kTierHigh = 3 };

[[nodiscard]] inline Tier tier_of_name(std::string_view name) {
    if (name.find("HIGH") != std::string_view::npos) return kTierHigh;
    if (name.find("MIDDLE") != std::string_view::npos) return kTierMiddle;
    if (name.find("LOW") != std::string_view::npos) return kTierLow;
    return kTierNone;
}

// An attack that can follow the current one, its place in the attack
// records (the order the game asks in), its tier, whether it is the strong
// choice, and the frames in which it is accepted.
struct FollowUp {
    std::uint16_t attack = kNoAttack;
    int order = 0;
    int tier = kTierNone;
    bool strong = false;
    std::vector<Window> windows;
};

// The follow-ups of `current` in the enabled entries, as battle 0x08AB81E0
// reads them: a stage counts when the stage before it is `current`; a stage
// of kNoAttack ends the entry. `order` gives an attack's index in the attack
// records (negative: not in them, left out) and `tier` its tier. Sorted by
// order; a window listed by several entries once. The strong ones are those
// of the highest tier, when the follow-ups have more than one: after a LOW
// hit the MIDDLE one, after a MIDDLE hit the HIGH one (MIDDLE again is then
// the weak choice).
template <typename Order, typename TierOf>
[[nodiscard]] std::vector<FollowUp> follow_ups(std::span<const Entry> entries, std::uint16_t current, Order order,
                                               TierOf tier) {
    std::vector<FollowUp> out;
    for (const Entry &entry : entries) {
        if (!entry.enabled) continue;
        for (std::size_t j = 1; j < entry.stages.size(); ++j) {
            const Stage &stage = entry.stages[j];
            if (stage.attack == kNoAttack) break;
            if (entry.stages[j - 1].attack != current) continue;
            const int index = order(stage.attack);
            if (index < 0) continue;
            const Window window{static_cast<float>(stage.min_frame),
                                stage.max_frame < 0 ? std::numeric_limits<float>::infinity()
                                                    : static_cast<float>(stage.max_frame)};
            auto it = std::find_if(out.begin(), out.end(), [&](const FollowUp &f) { return f.attack == stage.attack; });
            if (it == out.end()) {
                out.push_back(FollowUp{stage.attack, index, static_cast<int>(tier(stage.attack)), false, {}});
                it = out.end() - 1;
            }
            if (std::find(it->windows.begin(), it->windows.end(), window) == it->windows.end())
                it->windows.push_back(window);
        }
    }
    std::stable_sort(out.begin(), out.end(), [](const FollowUp &a, const FollowUp &b) { return a.order < b.order; });
    int lowest = kTierHigh + 1, highest = kTierNone - 1;
    for (const FollowUp &f : out) {
        lowest = std::min(lowest, f.tier);
        highest = std::max(highest, f.tier);
    }
    for (FollowUp &f : out) f.strong = highest > lowest && f.tier == highest;
    return out;
}

// The attack a press checked at `frame` gives: the first follow-up, in the
// records' order, with a window holding the frame. nullptr: none.
[[nodiscard]] inline const FollowUp *winner(std::span<const FollowUp> follow_ups, float frame) {
    for (const FollowUp &f : follow_ups)
        for (const Window &w : f.windows)
            if (frame >= w.begin && frame < w.end) return &f;
    return nullptr;
}

// The first run of frames in which a press gives a strong hit. The windows'
// edges are whole frames, so the answer is the same on each frame [k, k + 1).
// Frames from `limit` on are not looked at (an open-ended window).
[[nodiscard]] inline std::optional<Window> strong_window(std::span<const FollowUp> follow_ups, int limit = 600) {
    std::optional<Window> run;
    for (int k = 0; k < limit; ++k) {
        const FollowUp *f = winner(follow_ups, static_cast<float>(k));
        const bool strong = f != nullptr && f->strong;
        if (strong) {
            if (!run) run = Window{static_cast<float>(k), static_cast<float>(k + 1)};
            else run->end = static_cast<float>(k + 1);
        } else if (run) {
            break;
        }
    }
    return run;
}

// A press against the strong window: on time, or how many milliseconds early
// or late (the distance to the window's nearer edge).
enum class Verdict { OnTime, Early, Late };
struct Judgement {
    Verdict verdict = Verdict::OnTime;
    float ms_off = 0.0f;
};

[[nodiscard]] inline Judgement judge(float frame, Window window) {
    if (frame < window.begin) return {Verdict::Early, ms(window.begin - frame)};
    if (frame >= window.end) return {Verdict::Late, ms(frame - window.end)};
    return {Verdict::OnTime, 0.0f};
}

// The frame a press read now is checked at: the game reads the pad, then its
// update moves the motion clock on by `step` (2 at full speed) and asks.
[[nodiscard]] inline float checked_frame(float frame_now, float step) { return frame_now + step; }

// The live counter after the aim: the frame a press made now would be
// checked at. A press is seen at the game's next read and checked one step
// after it, so from the read at `frame` until the next one a press counts as
// frame + 2 steps: stairs, one step a read. The counter runs smoothly through
// the middle of each stair: frame + 1.5 steps, plus the part of the next read's
// interval gone (`since_read`, 0 to 1). While the clock stands still it holds
// on the stair, frame + 2 steps.
[[nodiscard]] inline float live_frame(float frame, float step, float since_read, bool moving) {
    if (!moving) return frame + 2.0f * step;
    return frame + 1.5f * step + step * std::clamp(since_read, 0.0f, 1.0f);
}

// --- Square: the HP link after two strong hits ---
//
// Square is not a follow-up: Jecht's `comb` has no HP attack after a Rush
// stage. His strong finishers (`HIGH`, `HIGH_UP`, `AIR_HIGH_DOWN`, the hit
// after two strong ones) have a short window right after a blow in which
// Square starts an HP attack at once: ranged event 0x37 in their event track
// (main 0x0882B7B4 sets motion +0x65 |= 1). Measured: a press checked in
// [start, end) links, one before or after does not, and a press before the
// window spends the link (a later one in it does nothing).

// One ranged event of a motion's event track (objx kind 8) as the game keeps
// it: frames [start, end), end 0xFFFF to the motion's end; its type; its
// conditions (0: any); its first four arguments.
struct RangedEvent {
    std::uint16_t start = 0;
    std::uint16_t end = 0xFFFFu;
    std::uint8_t type = 0;
    std::uint8_t variant = 0, mode = 0, form = 0, costume = 0;
    std::uint32_t args[4] = {};
};

inline constexpr std::uint8_t kHpLink = 0x37u;

// The frames in which Square starts an HP attack during a motion of this
// variant: the earliest HP link window. Events that ask for a mode, form or
// costume are left out (none of Jecht's does). nullopt: none.
[[nodiscard]] inline std::optional<Window> square_window(std::span<const RangedEvent> events, std::uint8_t variant) {
    std::optional<Window> best;
    for (const RangedEvent &e : events) {
        if (e.type != kHpLink) continue;
        if (e.variant != 0u && e.variant != variant) continue;
        if (e.mode != 0u || e.form != 0u || e.costume != 0u) continue;
        const Window w{static_cast<float>(e.start),
                       e.end == 0xFFFFu ? std::numeric_limits<float>::infinity() : static_cast<float>(e.end)};
        if (!best || w.begin < best->begin) best = w;
    }
    return best;
}

// Whether the line shows Square's aim rather than Circle's: once a press now
// would be checked (at `checked`) past Circle's strong window, or when the hit
// has none (Jecht's finishers have none).
[[nodiscard]] inline bool square_turn(const std::optional<Window> &circle, const std::optional<Window> &square,
                                      float checked) {
    if (!square) return false;
    return !circle || checked >= circle->end;
}

} // namespace d012::jecht_timing::rules
