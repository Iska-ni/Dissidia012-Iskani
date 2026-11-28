// Keeping the two fighters' frames level (docs/port/communication-mode.md,
// section 17.1). Each copy holds its frames to its own clock, so where they fall
// against each other is set by when each started and by every stall since. A
// copy's slack on a frame is how long before it ran that frame the other copy's
// input for it came, less than 0 when the input came after. The copy with less
// is ahead of the other, and holds its frames back until both have the same.
//
// A copy that cannot keep 30 frames a second (a slower machine) falls behind
// on every frame, not once. The copy ahead then learns how much it must hold
// each frame to keep its pace (the follow) and slows to it smoothly, instead
// of running ahead on guesses and stopping at the rollback window's edge
// (docs/port/netcode-review.md, 4.0). No game and no network in here:
// port/tests/d012_tests.cpp plays it out.
//
// MIT licence; see port/README.md.

#pragma once

#include <algorithm>
#include <chrono>
#include <climits>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

namespace d012::net {

// In an INPUT: this copy does not know its slack yet.
inline constexpr std::int16_t kNoSlack = INT16_MIN;

class FrameBalance {
public:
    using Clock = std::chrono::steady_clock;

    // How many frames the slack is averaged over, the least difference acted
    // on, the share of how far ahead this copy is that a frame holds back, the
    // share the follow learns each frame and the share of it forgotten (so that
    // once neither copy is slow, neither keeps holding the other back), more
    // forgotten while the two are within kLevel of each other (after a hitch at
    // a battle's start both copies may have learned some, and level they would
    // otherwise keep holding each other back for a minute), and the most a
    // frame is held back (3/4 of a frame: a copy slower than that is followed
    // at the rollback window's edge). Tuned on a model of two copies
    // (port/tests/d012_tests.cpp, play_balance) and checked with two copies of
    // the game: one 15% slow is followed within about 10 s, about 10 ms apart,
    // near or 300 ms away.
    static constexpr std::size_t kFrames = 16u;
    static constexpr double kMargin = 2.0;  // ms
    static constexpr double kShare = 1.0 / 32.0;
    static constexpr double kLearn = 1.0 / 4096.0;
    static constexpr double kForget = 1.0 / 2048.0;
    static constexpr double kLevel = 5.0;  // ms
    static constexpr double kForgetLevel = 1.0 / 128.0;
    static constexpr std::chrono::microseconds kMostHold{25000};
    // Without the follow (D012_NET_NO_FOLLOW), as before 27 November 2026: the
    // share alone, at most this.
    static constexpr std::chrono::microseconds kMostShare{1000};

    // Whether to learn the follow; off, the hold is as it was before it.
    void set_following(bool on) {
        following_ = on;
        if (!on) follow_ = 0.0;
    }

    // One frame's slack.
    void note(Clock::duration slack) {
        slacks_.push_back(std::chrono::duration<double, std::milli>(slack).count());
        if (slacks_.size() > kFrames) slacks_.erase(slacks_.begin());
        if (slacks_.size() < kFrames) return;
        double total = 0.0;
        for (const double s : slacks_) total += s;
        slack_ = total / static_cast<double>(slacks_.size());
        known_ = true;
    }
    // The other copy's average, from its latest INPUT.
    void hear(std::int16_t their_slack) { their_slack_ = their_slack; }

    [[nodiscard]] bool known() const { return known_; }
    [[nodiscard]] double slack() const { return slack_; }  // ms
    [[nodiscard]] std::int16_t their_slack() const { return their_slack_; }
    // This copy's average as an INPUT carries it.
    [[nodiscard]] std::int16_t sent_slack() const {
        return known_ ? static_cast<std::int16_t>(std::clamp(slack_, -30000.0, 30000.0)) : kNoSlack;
    }

    // How long to hold this frame back, without learning: kShare of how far
    // ahead this copy is, so the two copies meet in the middle over a second or
    // two, and the follow learned so far. Nothing for the copy that is behind
    // and has learned nothing, or while either slack is not known.
    [[nodiscard]] std::chrono::microseconds hold() const {
        if (!known_ || their_slack_ == kNoSlack) return std::chrono::microseconds(0);
        const double ahead = (static_cast<double>(their_slack_) - slack_) / 2.0;  // ms
        const double share = 2.0 * ahead <= kMargin ? 0.0 : ahead * kShare;
        const double most = static_cast<double>((following_ ? kMostHold : kMostShare).count()) / 1000.0;
        return std::chrono::microseconds(static_cast<long long>(std::clamp(share + follow_, 0.0, most) * 1000.0));
    }
    // The hold for this frame, once a frame: as hold(), after the follow has
    // learned from this frame. It grows while this copy stays ahead, shrinks
    // while it is behind and fades while level, so it settles on what the other
    // copy lacks a frame.
    [[nodiscard]] std::chrono::microseconds take_hold() {
        if (following_ && known_ && their_slack_ != kNoSlack) {
            const double ahead = (static_cast<double>(their_slack_) - slack_) / 2.0;  // ms
            const double most = static_cast<double>(kMostHold.count()) / 1000.0;
            const double forget = std::abs(ahead) <= kLevel ? kForgetLevel : kForget;
            follow_ = std::clamp(follow_ * (1.0 - forget) + ahead * kLearn, 0.0, most);
        }
        return hold();
    }
    // What this copy holds each frame to keep the other's pace, in ms.
    [[nodiscard]] double follow() const { return follow_; }

private:
    std::vector<double> slacks_;  // ms, the latest kFrames frames'
    double slack_ = 0.0;          // their average, once there are kFrames
    bool known_ = false;
    std::int16_t their_slack_ = kNoSlack;
    double follow_ = 0.0;  // ms a frame
    bool following_ = true;
};

// With rollback a frame does not wait for the other copy's input, so at any
// real distance that input comes after the frame has run. The slacks now known
// as frame `upto` runs: of every frame up to it whose input has come, when it
// ran (`ran`) less when its input came (`came`). Those frames leave both maps;
// frames still waiting for their input stay in `ran`.
inline std::vector<FrameBalance::Clock::duration> take_slacks(std::map<std::uint64_t, FrameBalance::Clock::time_point> &ran,
                                                              std::map<std::uint64_t, FrameBalance::Clock::time_point> &came,
                                                              std::uint64_t upto) {
    std::vector<FrameBalance::Clock::duration> slacks;
    for (auto it = came.begin(); it != came.end() && it->first <= upto; it = came.erase(it)) {
        const auto frame = ran.find(it->first);
        if (frame == ran.end()) continue;
        slacks.push_back(frame->second - it->second);
        ran.erase(frame);
    }
    return slacks;
}

} // namespace d012::net
