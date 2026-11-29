// Rollback's saved frames (d012_comm_battle.cpp): the last few battle frames'
// save states, each taken as the frame's handler is about to run. The game only
// ever goes back to a frame that ran on a guess of the other copy's input, and
// a frame whose input from the other copy was already in when it began runs on
// that input, so it is never guessed and never gone back to. Such a frame's
// save is skipped (docs/port/netcode-review.md, 4.2). A skipped frame's slot
// keeps its memory for the next save but is marked as holding nothing, so an
// older frame's state there is never taken for it.
//
// The battle's first frame is saved all the same (4.4): a save copies only
// the RAM written since the last save or restore and shares the rest with it,
// so with no save before it the first frame to run on a guess, which with
// good inputs can come a minute in, would copy all of RAM (27 ms on the Steam
// Deck, a hitch). In the battle's opening that copy is not felt.
//
// If a frame with no save is ever asked for (which the rule above says cannot
// happen), the latest frame before it that was saved serves instead: running
// on from any earlier frame's save, with the inputs every frame since had,
// reaches the same place. No game in here: port/tests/d012_tests.cpp plays it
// out.
//
// MIT licence; see port/README.md.

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace d012::comm_battle {

template <typename State>
class RollbackRing {
public:
    struct Found {
        std::uint32_t frame = 0;  // the frame the state is from: the one asked for, or an earlier one
        State *state = nullptr;
    };

    // Room for `frames` frames; emptied when the size changes.
    void resize(std::size_t frames) {
        if (slots_.size() == frames) return;
        slots_.assign(frames, Slot{});
        any_saved_ = false;
    }
    [[nodiscard]] std::size_t size() const { return slots_.size(); }

    // Whether any frame has been saved since the ring was emptied. A slot
    // keeps its state after a skip, so from the first save on the ring always
    // holds one (the battle's first frame is saved for that: 4.4).
    [[nodiscard]] bool any_saved() const { return any_saved_; }

    // The state to save `frame` into (reusing what the slot held before).
    State &save(std::uint32_t frame) {
        Slot &slot = slots_[frame % slots_.size()];
        slot.frame = frame;
        slot.saved = true;
        any_saved_ = true;
        return slot.state;
    }

    // `frame` began with the other copy's input in: nothing saved for it.
    void skip(std::uint32_t frame) {
        Slot &slot = slots_[frame % slots_.size()];
        slot.frame = frame;
        slot.saved = false;
    }

    // The state to go back to for `frame`: its own save, else the latest
    // earlier frame's still held; none if the ring holds no such frame.
    [[nodiscard]] std::optional<Found> find(std::uint32_t frame) {
        Slot *best = nullptr;
        for (Slot &slot : slots_) {
            if (!slot.saved || slot.frame == kNone || slot.frame > frame) continue;
            if (best == nullptr || slot.frame > best->frame) best = &slot;
        }
        if (best == nullptr) return std::nullopt;
        return Found{best->frame, &best->state};
    }

private:
    static constexpr std::uint32_t kNone = ~0u;
    struct Slot {
        std::uint32_t frame = kNone;
        bool saved = false;
        State state{};
    };
    std::vector<Slot> slots_;
    bool any_saved_ = false;
};

}  // namespace d012::comm_battle
