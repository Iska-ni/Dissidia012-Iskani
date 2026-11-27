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

#include "../decomp/pad_types.h"
#include "../decomp/replay_types.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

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

} // namespace

bool track_on() {
    static const bool on = flag("D012_REPLAY_TRACK");
    return on;
}

void dead_zone_call(Guest *g, gaddr out, gaddr in) {
    if (!track_on()) return;
    Recorder r;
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

void camera_input(Guest *g, int pad, bool input, float turn, float closer, float yaw, float look_closer) {
    if (!track_on() || pad < 0 || pad > 1) return;
    Recorder r;
    if (!recording_battle(g, r)) return;
    // Only while the replay task runs: battle phases 2 to 4.
    const std::int32_t phase = g_ld32s(g, r.field + FIELD_PHASE);
    if (phase < 2 || phase > 4) return;
    Recording &rec = recording();
    if (!rec.started) return;
    CameraSlot slot{};
    slot.present = 1u;
    if (input) slot = CameraSlot{1u, turn, closer, yaw, look_closer};
    const auto i = static_cast<std::size_t>(pad);
    put(rec.track.cameras[i], rec.camera_writes[i], r.clock, slot);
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
    // bits on every frame. (Edit, then Save data, of a replay loaded with its
    // track: the plan's step 3.)
    std::string why;
    if (!rec.started || !bits_match(track, data, why)) {
        log_line(folder + ": REPLAY.BIN (the port's recording is not this replay's: " +
                 (rec.started ? why : std::string("nothing recorded")) + ")");
        return;
    }
    if (!needed(track, why)) {
        log_line(folder + ": REPLAY.BIN (" + why + ")");
        return;
    }
    const std::vector<std::uint8_t> bytes = encode(track);
    data.insert(data.end(), bytes.begin(), bytes.end());
    file = "PCREPLAY.BIN";
    replaces = "REPLAY.BIN";
    log_line(folder + ": PCREPLAY.BIN, " + std::to_string(*frames) + " frames and a track of " +
             std::to_string(bytes.size()) + " bytes (" + why + ")");
}

} // namespace d012::replay
