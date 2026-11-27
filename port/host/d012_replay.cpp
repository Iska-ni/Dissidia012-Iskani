// Battle replays that keep the port's own input (d012_replay.hpp). MIT
// licence; see port/README.md.
//
// No game function is overridden for this. The pad poll runs before the
// replay task each frame (docs/research/replay-module.md 3.1), so at each
// dead-zone call the recorder's clock (+0xBDAC) is the frame it is about to
// record; the camera's updates read the same clock. Each slot is keyed by
// that clock, so when rollback goes back the frames run again write their
// slots again, and nothing goes into save states.
#include "d012_replay.hpp"

#include "d012_camera.hpp"
#include "d012_decomp_pad.hpp"
#include "d012_replay_track.hpp"
#include "d012_decomp_harness.hpp"
#include "d012_versus.hpp"

#include "../decomp/pad_types.h"
#include "../decomp/replay_types.h"

#include "hle/hle_common.hpp"
#include "portablekit/hle_extension.hpp"
#include "psprecomp/runtime.hpp"
#if defined(PORTABLEKIT_HAS_RENDERER)
#include "ui/message_dialog.hpp"
#endif

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>

namespace d012::replay {
namespace {

bool flag(const char *name) {
    const char *value = std::getenv(name);
    return value != nullptr && *value != '\0' && std::strcmp(value, "0") != 0;
}

bool tracing() {
    static const bool on = flag("D012_TRACE_REPLAY_TRACK");
    return on;
}

bool in_ram(Guest *g, gaddr address, std::uint32_t length) {
    const std::uint32_t offset = (address & 0x1FFFFFFFu) - GUEST_RAM_BASE;
    return address != 0u && offset < g->ram_size && g->ram_size - offset >= length;
}

float ldf(Guest *g, gaddr address) {
    const std::uint32_t w = g_ld32(g, address);
    float v;
    std::memcpy(&v, &w, 4);
    return v;
}

// The battle being recorded: FIELD and its replay, outside a replay's
// playback and while the replay is not full.
struct Recorder {
    gaddr field = 0u;
    gaddr replay = 0u;
    int state = -1;
    std::uint32_t clock = 0u;
};

bool recording_battle(Guest *g, Recorder &r) {
    if (!in_ram(g, G_BATTLE, 4u)) return false;
    r.field = g_ld32(g, G_BATTLE);
    if (!in_ram(g, r.field, FIELD_REPLAY + 4u)) return false;
    if (g_ld32s(g, r.field + FIELD_MODE) == FIELD_MODE_REPLAY) return false;
    r.replay = g_ld32(g, r.field + FIELD_REPLAY);
    if (!in_ram(g, r.replay, REPLAY_FLAGS + 4u)) return false;
    r.state = g_ld32s(g, r.replay + REPLAY_STATE);
    if (r.state != REPLAY_STATE_START && r.state != REPLAY_STATE_RECORDING) return false;
    if ((g_ld32(g, r.replay + REPLAY_FLAGS) & REPLAY_FLAG_FULL) != 0u) return false;
    r.clock = g_ld32(g, r.replay + REPLAY_FRAME_TOTAL);
    return r.clock < kMaxFrames;
}

// Which fighter's pad reads the raw pad whose stick vector is `out`: the
// pad the replay records (FIELD +0x38[i], its +0x5A0), its source raw pad.
int fighter_of(Guest *g, gaddr field, gaddr out) {
    for (int i = 0; i < 2; ++i) {
        const gaddr fighter = g_ld32(g, field + FIELD_FIGHTER0 + 4u * static_cast<std::uint32_t>(i));
        if (!in_ram(g, fighter, FIGHTER_PAD + 4u)) continue;
        const gaddr pad = g_ld32(g, fighter + FIGHTER_PAD);
        if (!in_ram(g, pad, LOGICALPAD_SRC + 4u)) continue;
        const gaddr src = g_ld32(g, pad + LOGICALPAD_SRC);
        if (src != 0u && src + PAD_STICK == out) return i;
    }
    return -1;
}

// Which fighter a battle camera belongs to: its owner (CAM_OWNER) against
// FIELD's two fighters.
int fighter_of_owner(Guest *g, gaddr field, gaddr owner) {
    if (owner == 0u) return -1;
    for (int i = 0; i < 2; ++i)
        if (g_ld32(g, field + FIELD_FIGHTER0 + 4u * static_cast<std::uint32_t>(i)) == owner) return i;
    return -1;
}

// The battle being recorded, and how often each slot was written (for
// D012_TRACE_REPLAY_TRACK: once a frame, more after a rollback).
struct Recording {
    Track track;
    bool started = false;  // a battle's start seen
    bool fresh = false;    // and no frame recorded since
    std::array<std::vector<std::uint16_t>, 2> stick_writes;
    std::array<std::vector<std::uint16_t>, 2> camera_writes;
};

Recording &recording() {
    static Recording r;
    return r;
}

void note_rules(Guest *g, Rules &rules) {
    rules = Rules{};
    if (decomp::analog_in_battle()) rules.switches |= kAnalogWalk;
    if (camera::enabled()) rules.switches |= kStickCamera;
    if (camera::mouse_enabled()) rules.switches |= kMouseCamera;
    rules.dead_zone = decomp::stick_dead_zone();
    rules.follow_degrees = camera::follow_degrees();
    const gaddr pads = g_ld32(g, G_PAD_MANAGER_PTR);
    if (in_ram(g, pads, PADMGR_DEAD_ZONE + 4u)) rules.game_dead_zone = ldf(g, pads + PADMGR_DEAD_ZONE);
}

// The replay's state 0, every poll from a battle's start until the
// recorder's first frame: the track cleared once, and the rules noted.
void at_start(Guest *g) {
    Recording &r = recording();
    if (!r.fresh) {
        r = Recording{};
        r.started = true;
        r.fresh = true;
        note_rules(g, r.track.rules);
        if (tracing()) {
            const Rules &rules = r.track.rules;
            std::printf("[replay] a battle's recording starts: switches %u, dead zone %.3f, follow %.1f, game dead "
                        "zone %.1f\n",
                        rules.switches, static_cast<double>(rules.dead_zone),
                        static_cast<double>(rules.follow_degrees), static_cast<double>(rules.game_dead_zone));
        }
        return;
    }
    note_rules(g, r.track.rules);
}

template <typename Slot>
void put(std::vector<Slot> &slots, std::vector<std::uint16_t> &writes, std::uint32_t clock, const Slot &slot) {
    if (slots.size() <= clock) slots.resize(clock + 1u);
    slots[clock] = slot;
    if (tracing()) {
        if (writes.size() <= clock) writes.resize(clock + 1u);
        if (writes[clock] < 0xFFFFu) ++writes[clock];
    }
}

// A stick byte from the dead-zone routine's input: a whole number from 0 to
// 255, or none (a pad with no stick gets 127.5).
bool byte_of(float v, std::uint8_t &b) {
    if (!(v >= 0.0f && v <= 255.0f) || v != static_cast<float>(static_cast<int>(v))) return false;
    b = static_cast<std::uint8_t>(static_cast<int>(v));
    return true;
}

// For D012_TRACE_REPLAY_TRACK: each stream's frames, how many were written
// once, more than once or never, and how many are present.
template <typename Slot>
void trace_stream(const char *kind, int index, const std::vector<Slot> &slots, const std::vector<std::uint16_t> &writes,
                  std::uint32_t frames) {
    std::uint32_t never = 0u, once = 0u, more = 0u, present = 0u, first_gap = frames;
    for (std::uint32_t f = 0; f < frames; ++f) {
        const std::uint16_t w = f < writes.size() ? writes[f] : 0u;
        if (w == 0u) {
            ++never;
            if (first_gap == frames) first_gap = f;
        } else if (w == 1u) {
            ++once;
        } else {
            ++more;
        }
        if (f < slots.size() && slots[f].present) ++present;
    }
    std::printf("[replay] %s %d: %u frames, written once %u, more %u, never %u (first %u), present %u\n", kind, index,
                frames, once, more, never, first_gap, present);
}

void log_line(const std::string &text) {
    std::printf("[replay] %s\n", text.c_str());
    std::fflush(stdout);
}

// ---- No Save Replay after a versus or online battle ---------------------------------

// The ending (battle 0x08B07324) sets up its "Save Replay" item, with the
// Options row Save Battle Replays On (option 0x12), by setting the item's state
// (battle 0x08B05040 on the item *0x08B05258: 0 offered, 1 shown unavailable).
// Skipping that one call leaves the ending as it is with the row Off: no item,
// and square saves nothing. Skipped
// - in a local versus battle: a replay keeps the battle's set-up, whose slot 1
//   is the CPU's, so played back player 2 would be the CPU and fight another
//   fight (local-versus.md 5);
// - in a Communication Mode battle (FIELD mode 5), online: not offered until a
//   later update tests online replays (replay-input-track.md step 6).
// Every other call is the game's. Whatever D012_REPLAY_TRACK says.
constexpr std::uint32_t kSetItemState = 0x08B05040u;
constexpr std::uint32_t kSaveReplayItem = 0x08B05258u;
constexpr std::int32_t kFieldModeCommunication = 5;

const char *no_replay_reason(Guest *g) {
    if (versus::active()) return "a versus battle";
    if (!in_ram(g, G_BATTLE, 4u)) return nullptr;
    const gaddr field = g_ld32(g, G_BATTLE);
    if (in_ram(g, field, FIELD_MODE + 4u) && g_ld32s(g, field + FIELD_MODE) == kFieldModeCommunication)
        return "an online battle";
    return nullptr;
}

void run_set_item_state(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    if (in.gpr[4] == g_ld32(g, kSaveReplayItem)) {
        if (const char *reason = no_replay_reason(g)) {
            log_line(std::string("no replay to save after ") + reason);
            out.v0 = 0u;
            return;
        }
    }
    GuestRegs regs{};
    for (int i = 0; i < 8; ++i) regs.a[i] = in.gpr[4 + i];
    for (int i = 0; i < 4; ++i) regs.f[i] = in.fpr[12 + i];
    decomp::call_original(g, kSetItemState, regs);
    out.v0 = regs.v0;
}

struct InstallNoReplay {
    InstallNoReplay() {
        static const decomp::Override overrides[] = {
            {kSetItemState, "no_replay_save", decomp::Module::BattleOverlay, decomp::Returns::Integer,
             &run_set_item_state},
        };
        decomp::add_overrides(overrides, 1u, true);
    }
} install_no_replay;

// ---- A refused load's message ------------------------------------------------------

// The messages of 3.6, short and plain.
constexpr const char *kNewerText = "This replay was made by a newer version. Update to play it.";
constexpr const char *kDamagedText = "This replay can't be played. Its file is damaged.";

// A PCREPLAY.BIN refused by after_load: its message, shown once the save
// utility is done, while the game is held at "visible" (install below).
struct Refusal {
    bool pending = false;
    std::string text;
    bool shown = false;
    std::atomic<bool> open{false};
};

Refusal &refusal() {
    static Refusal r;
    return r;
}

void refuse(const char *text) {
    Refusal &r = refusal();
    r.pending = true;
    r.text = text;
    r.shown = false;
    r.open = false;
}

// D012_TEST_REPLAY_DAMAGE=newer|crc|bits[,...]: a PCREPLAY.BIN saved on
// purpose as a newer version's, with a broken CRC, or with a track whose bytes
// do not give the replay's bits, to see each refusal (the plan's step 5). A
// list damages the PCREPLAY.BIN saves in turn, one each; later saves are
// whole.
std::string test_damage() {
    static std::vector<std::string> left = [] {
        std::vector<std::string> list;
        const char *value = std::getenv("D012_TEST_REPLAY_DAMAGE");
        std::string text = value != nullptr ? value : "";
        for (std::size_t at = 0; at <= text.size();) {
            const std::size_t comma = std::min(text.find(',', at), text.size());
            if (comma > at) list.push_back(text.substr(at, comma - at));
            at = comma + 1u;
        }
        std::reverse(list.begin(), list.end());
        return list;
    }();
    if (left.empty()) return {};
    std::string how = left.back();
    left.pop_back();
    return how;
}

void damage_for_test(Track &track, std::vector<std::uint8_t> &bytes, const std::string &how) {
    if (how == "bits") {
        // The first present slot of fighter 0 pushed full the other way on X.
        for (auto &slot : track.sticks[0]) {
            if (!slot.present) continue;
            slot.x = slot.x >= 0x80u ? 0u : 255u;
            break;
        }
        bytes = encode(track);
    } else if (how == "newer" && bytes.size() > 8u) {
        const std::uint16_t newer = kFormatVersion + 1u;
        bytes[4] = static_cast<std::uint8_t>(newer & 0xFFu);
        bytes[5] = static_cast<std::uint8_t>(newer >> 8);
        const std::uint32_t crc = crc32(std::span<const std::uint8_t>(bytes.data(), bytes.size() - 4u));
        for (int i = 0; i < 4; ++i) bytes[bytes.size() - 4u + static_cast<std::size_t>(i)] =
            static_cast<std::uint8_t>(crc >> (8 * i));
    } else if (how == "crc" && bytes.size() > 16u) {
        bytes[bytes.size() / 2u] ^= 0x55u;
    } else {
        return;
    }
    log_line("D012_TEST_REPLAY_DAMAGE=" + how + ": the track is saved damaged on purpose");
}

// ---- Playback --------------------------------------------------------------------

// The track of the PCREPLAY.BIN loaded last, held for its playback.
struct Held {
    bool held = false;
    std::string folder;
    Track track;
};

Held &held() {
    static Held h;
    return h;
}

// A saved replay playing: FIELD's mode 9 and the replay's state 2, its
// player's clock (+0xBDE4) the frame the injection is feeding.
bool playing_battle(Guest *g, Recorder &r) {
    if (!in_ram(g, G_BATTLE, 4u)) return false;
    r.field = g_ld32(g, G_BATTLE);
    if (!in_ram(g, r.field, FIELD_REPLAY + 4u)) return false;
    if (g_ld32s(g, r.field + FIELD_MODE) != FIELD_MODE_REPLAY) return false;
    r.replay = g_ld32(g, r.field + FIELD_REPLAY);
    if (!in_ram(g, r.replay, REPLAY_FLAGS + 4u)) return false;
    r.state = g_ld32s(g, r.replay + REPLAY_STATE);
    if (r.state != REPLAY_STATE_PLAYING) return false;
    const std::int32_t clock = g_ld32s(g, r.replay + REPLAY_PLAY_FRAME);
    if (clock < 0) return false;
    r.clock = static_cast<std::uint32_t>(clock);
    return true;
}

// The playback under way: whether the held track plays with it.
struct Playback {
    bool at_start = false;  // its frame 0 seen (a rewind zeroes the clock again)
    bool attached = false;  // the held track plays with it
    bool dropped = false;   // a frame's bits differed: the rest plays as the game's bits give
    std::uint32_t swaps = 0u, kept = 0u, last_clock = 0u, camera_inputs = 0u;
    // For D012_TRACE_REPLAY_TRACK: the dead-zone calls each fighter's pad got
    // a frame (the injection's: one a frame), and the updates of each
    // fighter's camera.
    std::array<std::vector<std::uint16_t>, 2> calls;
    std::array<std::vector<std::uint16_t>, 2> camera_calls;
};

Playback &playback() {
    static Playback p;
    return p;
}

// The key of the replay object in memory, as of its file: the plaintext is
// the object from +0x0000 to +0xBDB8 after the save code's 0xE8 bytes
// (docs/research/replay-module.md 5).
std::optional<std::uint64_t> object_key(Guest *g, gaddr replay) {
    constexpr std::uint32_t kObject = REPLAY_STATE;  // +0x0000..+0xBDB8
    if (!in_ram(g, replay, kObject)) return std::nullopt;
    std::vector<std::uint8_t> plain(kNativeSize, 0u);
    plain[0] = 1u;
    plain[4] = static_cast<std::uint8_t>(kNativeSize & 0xFFu);
    plain[5] = static_cast<std::uint8_t>((kNativeSize >> 8) & 0xFFu);
    std::memcpy(plain.data() + 0xE8u, g_ptr(g, replay, kObject), kObject);
    return native_key(plain);
}

void trace_playback(const Playback &pb) {
    if (!tracing() || !pb.attached) return;
    const auto count = [&](const char *what, int i, const std::vector<std::uint16_t> &calls) {
        std::uint32_t never = 0u, once = 0u, more = 0u;
        for (std::uint32_t f = 0; f <= pb.last_clock; ++f) {
            const std::uint16_t c = f < calls.size() ? calls[f] : 0u;
            if (c == 0u) ++never;
            else if (c == 1u) ++once;
            else ++more;
        }
        std::printf("[replay] played fighter %d's %s: frames 0 to %u, a call once %u, more %u, never %u\n", i, what,
                    pb.last_clock, once, more, never);
    };
    for (int i = 0; i < 2; ++i) {
        count("stick", i, pb.calls[static_cast<std::size_t>(i)]);
        count("camera", i, pb.camera_calls[static_cast<std::size_t>(i)]);
    }
    std::printf("[replay] played: %u stick slots swapped in, %u left as the game rebuilt them, %u camera inputs%s\n",
                pb.swaps, pb.kept, pb.camera_inputs, pb.dropped ? "; the track was dropped" : "");
    std::fflush(stdout);
}

// Frame 0 of a playback (its start, or a rewind): the held track plays with
// it when it is this replay's.
void start_playback(Guest *g, const Recorder &r) {
    Playback &pb = playback();
    trace_playback(pb);
    pb = Playback{};
    pb.at_start = true;
    const Held &h = held();
    if (!h.held) {
        if (tracing()) log_line("a replay plays without a track: none was loaded with it");
        return;
    }
    const auto key = object_key(g, r.replay);
    if (!key || *key != h.track.key) {
        char line[128];
        std::snprintf(line, sizeof line, "a replay plays without a track: its key %016llX is not the held track's",
                      static_cast<unsigned long long>(key.value_or(0u)));
        log_line(line);
        return;
    }
    pb.attached = true;
    log_line(h.folder + ": playing with its track, " + std::to_string(h.track.frames) + " frames");
}

// The injection (main 0x08872304) polls a fighter's pad with the stick
// bytes it rebuilt from the frame's bits (0, 127 or 254 an axis): the
// track's bytes for that frame go in their place, when they give the same
// bits.
void play_call(Guest *g, const Recorder &r, gaddr out, gaddr in) {
    const int fighter = fighter_of(g, r.field, out);
    if (fighter < 0) return;
    Playback &pb = playback();
    if (r.clock == 0u) {
        if (!pb.at_start) start_playback(g, r);
    } else {
        pb.at_start = false;
    }
    if (!pb.attached || pb.dropped) return;
    const auto i = static_cast<std::size_t>(fighter);
    pb.last_clock = std::max(pb.last_clock, r.clock);
    if (tracing()) {
        auto &calls = pb.calls[i];
        if (calls.size() <= r.clock) calls.resize(r.clock + 1u);
        if (calls[r.clock] < 0xFFFFu) ++calls[r.clock];
    }
    const Track &track = held().track;
    const auto &slots = track.sticks[i];
    if (r.clock >= slots.size() || !slots[r.clock].present) return;
    const StickSlot &slot = slots[r.clock];
    std::uint8_t rx = 0u, ry = 0u;
    if (!in_ram(g, in, 8u) || !byte_of(ldf(g, in), rx) || !byte_of(ldf(g, in + 4u), ry)) {
        ++pb.kept;
        return;
    }
    const float dz = track.rules.game_dead_zone;
    if (stick_directions(rx, ry, dz) != stick_directions(slot.x, slot.y, dz)) {
        // At frame 0 the menu's hand-off clears the pads through the same
        // injection before the playback runs: leave that call alone.
        if (r.clock == 0u) {
            ++pb.kept;
            return;
        }
        pb.dropped = true;
        char line[160];
        std::snprintf(line, sizeof line,
                      "fighter %d's stick at frame %u gives other bits than the replay (%u,%u against %u,%u): the "
                      "rest plays as the game's bits give",
                      fighter, r.clock, slot.x, slot.y, rx, ry);
        log_line(line);
        return;
    }
    g_stf(g, in, static_cast<float>(slot.x));
    g_stf(g, in + 4u, static_cast<float>(slot.y));
    ++pb.swaps;
}

} // namespace

// On unless D012_REPLAY_TRACK=0.
bool track_on() {
    static const bool on = [] {
        const char *text = std::getenv("D012_REPLAY_TRACK");
        return text == nullptr || *text == '\0' || std::strcmp(text, "0") != 0;
    }();
    return on;
}

void dead_zone_call(Guest *g, gaddr out, gaddr in) {
    if (!track_on()) return;
    Recorder r;
    if (playing_battle(g, r)) {
        play_call(g, r, out, in);
        return;
    }
    // A playback that has stopped (the system pad is polled every frame).
    if (Playback &pb = playback(); pb.at_start || pb.attached) {
        trace_playback(pb);
        pb = Playback{};
    }
    if (!recording_battle(g, r)) return;
    const int fighter = fighter_of(g, r.field, out);
    if (fighter < 0) return;
    if (r.state == REPLAY_STATE_START)
        at_start(g);
    else
        recording().fresh = false;
    StickSlot slot{};
    if (in_ram(g, in, 8u) && byte_of(ldf(g, in), slot.x) && byte_of(ldf(g, in + 4u), slot.y)) slot.present = 1u;
    Recording &rec = recording();
    const auto i = static_cast<std::size_t>(fighter);
    put(rec.track.sticks[i], rec.stick_writes[i], r.clock, slot);
}

void camera_input(Guest *g, gaddr owner, bool input, float turn, float closer, float yaw, float look_closer) {
    if (!track_on()) return;
    Recorder r;
    if (!recording_battle(g, r)) return;
    // Only while the replay task runs: battle phases 2 to 4.
    const std::int32_t phase = g_ld32s(g, r.field + FIELD_PHASE);
    if (phase < 2 || phase > 4) return;
    const int fighter = fighter_of_owner(g, r.field, owner);
    if (fighter < 0) return;
    Recording &rec = recording();
    if (!rec.started) return;
    CameraSlot slot{};
    slot.present = 1u;
    if (input) slot = CameraSlot{1u, turn, closer, yaw, look_closer};
    const auto i = static_cast<std::size_t>(fighter);
    put(rec.track.cameras[i], rec.camera_writes[i], r.clock, slot);
}

bool camera_from_track(Guest *g, gaddr owner, bool &input, float &turn, float &closer, float &yaw,
                       float &look_closer) {
    if (!track_on()) return false;
    Playback &pb = playback();
    if (!pb.attached || pb.dropped) return false;
    Recorder r;
    if (!playing_battle(g, r)) return false;
    input = false;
    turn = closer = yaw = look_closer = 0.0f;
    const int fighter = fighter_of_owner(g, r.field, owner);
    if (fighter < 0) return true;
    const auto i = static_cast<std::size_t>(fighter);
    if (tracing()) {
        auto &calls = pb.camera_calls[i];
        if (calls.size() <= r.clock) calls.resize(r.clock + 1u);
        if (calls[r.clock] < 0xFFFFu) ++calls[r.clock];
    }
    const auto &slots = held().track.cameras[i];
    if (r.clock >= slots.size() || !slots[r.clock].present) return true;
    const CameraSlot &slot = slots[r.clock];
    turn = slot.turn;
    closer = slot.closer;
    yaw = slot.yaw;
    look_closer = slot.look_closer;
    input = turn != 0.0f || closer != 0.0f || yaw != 0.0f || look_closer != 0.0f;
    if (input) ++pb.camera_inputs;
    return true;
}

void before_save(const std::string &folder, std::string &file, std::vector<std::uint8_t> &data,
                 std::string &replaces) {
    if (!track_on() || file != "REPLAY.BIN" || !is_native(data)) return;
    // A replay the game's bits replay: the slot's PCREPLAY.BIN, if any, goes.
    replaces = "PCREPLAY.BIN";
    const auto frames = native_frames(data);
    const auto key = native_key(data);
    if (!frames || !key) {
        log_line(folder + ": REPLAY.BIN (its records are out of range)");
        return;
    }
    if (tracing()) {
        char line[96];
        std::snprintf(line, sizeof line, "%s: the game's %zu bytes, CRC-32 %08X, key %016llX", folder.c_str(),
                      data.size(), crc32(data), static_cast<unsigned long long>(*key));
        log_line(line);
    }
    const Recording &rec = recording();
    Track track = rec.track;
    track.frames = *frames;
    track.key = *key;
    for (auto &s : track.sticks)
        if (s.size() > *frames) s.resize(*frames);
    for (auto &c : track.cameras)
        if (c.size() > *frames) c.resize(*frames);
    if (tracing()) {
        for (int i = 0; i < 2; ++i) {
            trace_stream("stick", i, track.sticks[static_cast<std::size_t>(i)],
                         rec.stick_writes[static_cast<std::size_t>(i)], *frames);
            trace_stream("camera", i, track.cameras[static_cast<std::size_t>(i)],
                         rec.camera_writes[static_cast<std::size_t>(i)], *frames);
        }
    }
    // The recording is this replay's when its sticks give the replay's own
    // bits on every frame. Otherwise the track loaded with a PCREPLAY.BIN is,
    // when the key is its own: Edit, then Save data, of that replay.
    std::string why;
    if (!rec.started || !bits_match(track, data, why)) {
        const Held &h = held();
        if (h.held && h.track.key == *key && h.track.frames == *frames) {
            track = h.track;
            why.clear();
        } else {
            log_line(folder + ": REPLAY.BIN (the port's recording is not this replay's: " +
                     (rec.started ? why : std::string("nothing recorded")) + ")");
            return;
        }
    }
    if (!needed(track, why)) {
        log_line(folder + ": REPLAY.BIN (" + why + ")");
        return;
    }
    std::vector<std::uint8_t> bytes = encode(track);
    if (const std::string how = test_damage(); !how.empty()) damage_for_test(track, bytes, how);
    data.insert(data.end(), bytes.begin(), bytes.end());
    file = "PCREPLAY.BIN";
    replaces = "REPLAY.BIN";
    log_line(folder + ": PCREPLAY.BIN, " + std::to_string(*frames) + " frames and a track of " +
             std::to_string(bytes.size()) + " bytes (" + why + ")");
}

std::string file_to_load(const std::string &, const std::string &file, const std::vector<std::string> &held_files) {
    if (!track_on() || file != "REPLAY.BIN") return {};
    const auto holds = [&](const char *name) {
        return std::find(held_files.begin(), held_files.end(), name) != held_files.end();
    };
    // A PSP or an older port may have left a REPLAY.BIN beside a
    // PCREPLAY.BIN: the game's own file wins (3.5, both files in one folder).
    if (holds("REPLAY.BIN")) return "REPLAY.BIN";
    if (holds("PCREPLAY.BIN")) return "PCREPLAY.BIN";
    return {};
}

bool after_load(const std::string &folder, const std::string &file, std::span<const std::uint8_t> data,
                std::string &reason) {
    if (!track_on()) return true;
    if (file == "REPLAY.BIN") {
        held() = Held{};
        return true;
    }
    if (file != "PCREPLAY.BIN") return true;
    held() = Held{};
    if (data.size() < kNativeSize || !is_native(data.first(kNativeSize))) {
        reason = "its replay data is damaged";
        log_line(folder + ": PCREPLAY.BIN refused, " + reason);
        refuse(kDamagedText);
        return false;
    }
    const auto native = data.first(kNativeSize);
    const DecodeResult decoded = decode(data.subspan(kNativeSize));
    if (decoded.status != Decoded::Ok) {
        reason = decoded.status == Decoded::Newer ? decoded.reason
                                                  : "its track is damaged (" + decoded.reason + ")";
        log_line(folder + ": PCREPLAY.BIN refused, " + reason);
        refuse(decoded.status == Decoded::Newer ? kNewerText : kDamagedText);
        return false;
    }
    const auto key = native_key(native);
    std::string why;
    if (!key || *key != decoded.track.key) {
        reason = "its track is another battle's";
    } else if (!bits_match(decoded.track, native, why)) {
        reason = "its track does not give the replay's bits (" + why + ")";
    }
    if (!reason.empty()) {
        log_line(folder + ": PCREPLAY.BIN refused, " + reason);
        refuse(kDamagedText);
        return false;
    }
    Held &h = held();
    h.held = true;
    h.folder = folder;
    h.track = decoded.track;
    log_line(folder + ": PCREPLAY.BIN loaded, a track of " + std::to_string(h.track.frames) + " frames held for its "
             "playback");
    return true;
}

const Rules *playback_rules(Guest *g) {
    if (!track_on()) return nullptr;
    const Playback &pb = playback();
    if (!pb.attached || pb.dropped) return nullptr;
    Recorder r;
    if (!playing_battle(g, r)) return nullptr;
    return &held().track.rules;
}

// A refused load comes back to the game as broken data (0x80110306), and the
// game goes back to the Creation menu with no message (3.6). The status poll
// is wrapped: once the save utility is done (status 3) with a refusal of the
// port's pending, the message opens, and the game sees "visible" (2) until it
// is closed; then the utility's own status. With no window to draw it in,
// the refusal is only logged. A new request forgets a refusal not shown.
void install(portablekit::HleRegistrar &hle) {
    if (!track_on()) return;
    constexpr std::uint32_t kInitStart = 0x50C4CD57u, kGetStatus = 0x8874DBE0u;
    constexpr std::uint32_t kVisible = 2u, kQuit = 3u;
    const portablekit::HleFunction init = hle.bound_function("sceUtility", kInitStart);
    const portablekit::HleFunction status = hle.bound_function("sceUtility", kGetStatus);
    if (!init || !status) {
        std::cerr << "[replay] the save utility is not bound; a refused replay is not explained\n";
        return;
    }
    hle.bind("sceUtility", kInitStart, [init](psprecomp::Runtime &rt, psprecomp::AllegrexContext &ctx) {
        Refusal &r = refusal();
        if (!r.open) r.pending = false;
        init(rt, ctx);
    });
    hle.bind("sceUtility", kGetStatus, [status](psprecomp::Runtime &rt, psprecomp::AllegrexContext &ctx) {
        status(rt, ctx);
        Refusal &r = refusal();
        if (!r.pending || ctx.gpr[2] != kQuit) return;
        if (!r.shown) {
            r.shown = true;
#if defined(PORTABLEKIT_HAS_RENDERER)
            namespace ui = portablekit::ui;
            ui::MessageRequest request;
            request.text = r.text;
            r.open = ui::open_game_message(std::move(request), [](ui::MessageAnswer) { refusal().open = false; });
#endif
            log_line(std::string("refused replay: \"") + r.text + "\"" + (r.open ? "" : " (no window: not shown)"));
        }
        if (r.open) {
            ctx.gpr[2] = kVisible;
            return;
        }
        r.pending = false;
    });
}

} // namespace d012::replay
