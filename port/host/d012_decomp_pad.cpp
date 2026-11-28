// The decompiled pad functions (port/decomp/pad*.c) as native overrides, and
// the port's analog movement on the world map. See
// docs/port/analog-movement.md. MIT licence; see port/README.md.
//
// On by default: the pad module's dead-zone routine (main 0x08872138) runs
// as decompiled C that does exactly what the game's does and also keeps,
// port-side, the stick as a radial dead zone gives it; the world map
// walker's input (battle 0x08B38A0C) takes that stick's direction in place
// of the eight-way bits. Both are reached from their own unit only because
// the corpus is generated with psp_recomp --dispatch-call for them.
//
// D012_NO_SMOOTH_STICK=1   none of it: the game's own functions.
// D012_STICK_DEAD_ZONE=F   the radial dead zone, a fraction of the nub's range
//                          (default 0.1; the host's own, input.dead_zone, is
//                          applied before it).
// D012_DECOMP_PAD=1        also the pad accessors; with the switch above, the
//                          decompiled dead zone and walk as the game's.
// D012_TRACE_PAD_CALLS=1   the accessors in, each caller and mask logged once.
// D012_TRACE_WALK=1        every walk input logged: stick, direction used,
//                          result, the walker's position.
//
// Battle fighters walk by the stick too, with Controls > Analog movement in
// battle (on by default; settings.ini game.analog_battle):
// D012_SMOOTH_STICK_BATTLE=0 or 1 sets it instead, and the row shows so.

#include "d012_comm_battle.hpp"
#include "d012_decomp_harness.hpp"
#include "d012_decomp_pad.hpp"
#include "d012_net.hpp"
#include "d012_replay.hpp"

#include "../decomp/battle_camera.h"

#include "../decomp/pad_types.h"
#include "../decomp/replay_types.h"

#include "install/user_data.hpp"
#include "snapshot.hpp"

#if defined(PORTABLEKIT_HAS_RENDERER)
#include "ui/ui.hpp"
#include "ui/widgets.hpp"
#endif

#include <any>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

namespace d012::decomp {
namespace {

std::uint32_t a(const CallState &in, int i) { return in.gpr[4 + i]; }
std::uint32_t ra(const CallState &in) { return in.gpr[31]; }

bool flag(const char *name) {
    const char *value = std::getenv(name);
    return value != nullptr && *value != '\0' && std::strcmp(value, "0") != 0;
}

bool smooth() {
    static const bool on = !flag("D012_NO_SMOOTH_STICK");
    return on;
}

float dead_zone() {
    static const float value = [] {
        const char *text = std::getenv("D012_STICK_DEAD_ZONE");
        const float v = text != nullptr ? std::strtof(text, nullptr) : 0.1f;
        return v >= 0.0f && v <= 0.9f ? v : 0.1f;
    }();
    return value;
}

// ---- The stick, port-side ------------------------------------------------------

// What the dead-zone routine last wrote to each stick vector (a RawPad's
// +0x20), and the port's stick from the same bytes.
struct Stick {
    std::array<std::uint8_t, 16> game{};
    PadAnalog smooth{};
};
std::map<gaddr, Stick> &sticks() {
    static std::map<gaddr, Stick> m;
    return m;
}

void run_dead_zone(Guest *g, const CallState &in, GuestRegs &out) {
    std::uint32_t lo = 0, hi = 0;
    pad_apply_dead_zone(g, a(in, 0), a(in, 1), &lo, &hi);
    out.v0 = lo;
    out.v1 = hi;
}

GuestRegs args_of(const CallState &in) {
    GuestRegs r{};
    for (int i = 0; i < 4; ++i) r.a[i] = in.gpr[4 + i];
    for (int i = 0; i < 4; ++i) r.a[4 + i] = in.gpr[8 + i];
    for (int i = 0; i < 4; ++i) r.f[i] = in.fpr[12 + i];
    return r;
}

// Whether the stick bytes a dead-zone call gets are off centre (a pad with
// no stick gets 127.5, one at rest 128).
bool stick_pushed(Guest *g, gaddr in) {
    float x, y;
    std::memcpy(&x, g_ptr(g, in, 4), 4);
    std::memcpy(&y, g_ptr(g, in + 4u, 4), 4);
    return std::fabs(x - 127.5f) > 1.0f || std::fabs(y - 127.5f) > 1.0f;
}

void trace_fighter(Guest *g, gaddr out);
void latch_battle_analog(Guest *g);

// The game's routine, and the port's stick kept beside it. The differential
// test checks the first calls (at boot, the stick at rest) and, as a probe
// of their own, calls with the stick pushed.
void run_dead_zone_smooth(Guest *g, const CallState &in, GuestRegs &out) {
    latch_battle_analog(g);
    trace_fighter(g, a(in, 0));
    if (verifying() && stick_pushed(g, a(in, 1)))
        verify_probe("pad_apply_dead_zone (stick pushed)", F_PAD_APPLY_DEAD_ZONE, Returns::Integer64, run_dead_zone, in,
                     args_of(in));
    // The bytes this call reads, kept with a battle's replay (d012_replay.cpp).
    replay::dead_zone_call(g, a(in, 0), a(in, 1));
    run_dead_zone(g, in, out);
    Stick &s = sticks()[a(in, 0)];
    std::memcpy(s.game.data(), g_ptr(g, a(in, 0), 16), 16);
    // A replay playing with its track: the dead zone it was recorded with.
    const replay::Rules *played = replay::playback_rules(g);
    s.smooth = pad_smooth_stick(g, a(in, 1), played != nullptr ? played->dead_zone : dead_zone());
}

// The port's stick for a pad, when it is the one that moves the walker:
// a LogicalPad, not muted, its walk bits taken from the stick's direction
// bits, and its stick vector the one the dead-zone routine last made for its
// source pad (so the stick is this frame's).
const char *g_walk_refusal = "";

bool battle_fighter(Guest *g, gaddr walker) {
    const gaddr battle = g_ld32(g, G_BATTLE);
    return battle != 0u &&
           (g_ld32(g, battle + BATTLE_FIGHTER0) == walker || g_ld32(g, battle + BATTLE_FIGHTER1) == walker);
}

// ---- The analog walk in battle: the setting, and each battle's -------------

constexpr const char *kAnalogBattleKey = "game.analog_battle";
constexpr std::int32_t kFieldModeCommunication = 5;

// D012_SMOOTH_STICK_BATTLE=0 or 1, or null when the player's setting decides.
const char *analog_forced() {
    const char *text = std::getenv("D012_SMOOTH_STICK_BATTLE");
    return text != nullptr && *text != '\0' ? text : nullptr;
}

// Controls > Analog movement in battle, on by default; settings.ini's
// game.analog_battle, which PortableKit's own settings leave alone.
std::atomic<bool> &analog_setting() {
    static std::atomic<bool> value{[] {
        if (const char *text = analog_forced(); text != nullptr) return std::strcmp(text, "0") != 0;
        try {
            const std::filesystem::path dir = portablekit::install::user_data_directory();
            if (!std::filesystem::exists(dir / portablekit::install::kSettingsFile)) return true;
            const portablekit::install::SettingsEntries entries = portablekit::install::read_settings_file(dir);
            if (const auto found = entries.find(kAnalogBattleKey); found != entries.end()) {
                const std::string &text = found->second;
                return !(text == "0" || text == "off" || text == "false");
            }
        } catch (const std::exception &e) {
            std::cerr << "[pad] settings.ini not read for " << kAnalogBattleKey << ": " << e.what() << "\n";
        }
        return true;
    }()};
    return value;
}

// The battle's own: the setting as it was until the battle reached its phase
// 2 (where the replay task starts and the fighters can move), then held to
// the battle's end. A change in the menu during a fight counts from the next,
// and a battle's replay records the rules it was fought by (d012_replay.cpp's
// note_rules reads it at the recording's start).
struct BattleAnalog {
    bool on = true;
    bool held = false;
};
BattleAnalog &battle_analog_state() {
    static BattleAnalog state{analog_setting().load()};
    return state;
}

// Every poll: no battle, or one not yet at phase 2, follows the setting.
void latch_battle_analog(Guest *g) {
    BattleAnalog &b = battle_analog_state();
    const gaddr battle = g_ld32(g, G_BATTLE);
    const bool fighting = battle != 0u && (battle & 0x1FFFFFFFu) >= 0x08800000u &&
                          g_ld32s(g, battle + FIELD_PHASE) >= 2;
    if (!fighting) {
        b.on = analog_setting().load(std::memory_order_relaxed);
        b.held = false;
        return;
    }
    if (!b.held) {
        b.held = true;
        if (smooth())
            std::printf("[pad] this battle: analog movement %s (Controls > Analog movement in battle)\n",
                        b.on ? "on" : "off");
    }
}

bool in_battle_too() { return battle_analog_state().on; }

// Whether a battle fighter, walked by `pad`, walks by the stick. A
// Communication Mode battle on the port's link: by its own player's choice,
// which each copy sends as the battle links (d012_net.cpp), so both copies
// walk each fighter alike. One on the game's own exchange: never, since that
// carries eight-way bits only and the other copy's choice is not known. Any
// other battle: this copy's, as the battle began.
bool battle_walks_analog(Guest *g, gaddr pad) {
    const gaddr battle = g_ld32(g, G_BATTLE);
    if (battle == 0u || g_ld32s(g, battle + FIELD_MODE) != kFieldModeCommunication) return in_battle_too();
    if (!comm_battle::active(g)) return false;
    const gaddr pads = g_ld32(g, G_PAD_MANAGER);
    for (int player = 0; player < 2; ++player)
        if (pad == pads + PAD_LOGICAL0 + PAD_LOGICAL_SIZE * static_cast<std::uint32_t>(player))
            return net::battle::camera(player).analog_walk;
    return false;
}

#if defined(PORTABLEKIT_HAS_RENDERER)
// Controls > Battle, kept in settings.ini as PortableKit keeps its own.
void controls_rows() {
    namespace ui = portablekit::ui;
    ui::section("Battle");
    ui::RowOptions options;
    options.description = "Your fighter walks where the left stick points, not only in eight directions. "
                          "Online, each player's own choice moves their own fighter. Changes count from the next "
                          "battle.";
    if (analog_forced() != nullptr) {
        options.disabled = true;
        options.note = "Set by D012_SMOOTH_STICK_BATTLE";
    } else if (!smooth()) {
        options.disabled = true;
        options.note = "Set by D012_NO_SMOOTH_STICK";
    }
    const bool on = analog_setting().load();
    if (!ui::toggle_row("Analog movement in battle", on, options)) return;
    analog_setting().store(!on);
    try {
        const std::filesystem::path dir = portablekit::install::user_data_directory();
        portablekit::install::SettingsEntries entries = portablekit::install::read_settings_file(dir);
        entries[kAnalogBattleKey] = on ? "0" : "1";
        portablekit::install::write_settings_file(dir, entries);
    } catch (const std::exception &e) {
        std::cerr << "[pad] settings.ini not written for " << kAnalogBattleKey << ": " << e.what() << "\n";
    }
}
#endif

bool walk_stick(Guest *g, gaddr walker, gaddr pad, PadAnalog &analog) {
    if (pad_muted(g)) return g_walk_refusal = "muted", false;
    if (!pad_moves_on_stick(g, pad, G_WM_MASK_UP, G_WM_MASK_DOWN, G_WM_MASK_LEFT, G_WM_MASK_RIGHT))
        return g_walk_refusal = "walk not on the stick", false;
    const gaddr src = g_ld32(g, pad + LOGICALPAD_SRC);
    const auto found = sticks().find(src + PAD_STICK);
    if (found == sticks().end()) {
        // The dead-zone routine is called only from its own unit: without
        // psp_recomp --dispatch-call for it the override never runs.
        static bool warned = false;
        if (sticks().empty() && !warned) {
            warned = true;
            std::fprintf(stderr, "[pad] smooth stick: the dead-zone routine (main 0x08872138) never reached its "
                                 "override; regenerate the main corpus with psp_recomp --dispatch-call 0x08872138 "
                                 "(docs/port/analog-movement.md). Walking stays eight-way.\n");
        }
        return g_walk_refusal = "no stick", false;
    }
    if (std::memcmp(found->second.game.data(), g_ptr(g, pad + PAD_STICK, 16), 16) != 0)
        return g_walk_refusal = "stale stick", false;
    analog = found->second.smooth;
    // A replay playing with its track (d012_replay.cpp): its sticks are the
    // battle's own bytes, and it walks by the rules it was recorded with.
    const replay::Rules *played = replay::playback_rules(g);
    // Battle fighters walk by the stick as the battle's analog walk says
    // (analog-movement.md section 8): the track's rules in its replay.
    const bool battle_analog =
        played != nullptr ? (played->switches & replay::kAnalogWalk) != 0u : battle_walks_analog(g, pad);
    if (!battle_analog && battle_fighter(g, walker)) return g_walk_refusal = "battle", false;
    // Without a track, a saved replay plays its fighters' pads from eight-way
    // bits, each stick rebuilt as 0, 127 or 254 a side (main 0x08872304),
    // through this frame's dead-zone call, so the checks above pass. The
    // port's stick from those bytes is a little off the game's eight ways
    // (0.45 degrees straight, 45.2 diagonally): a replay walked by it would
    // drift from the battle it recorded. Last, so that D012_TRACE_WALK's
    // "replay" says the rest passed.
    if (pad_replay_playing(g) && played == nullptr) return g_walk_refusal = "replay", false;
    g_walk_refusal = "";
    return true;
}

// The last walk input of each walker: whether it took the port's stick, for
// the camera's follow (d012_camera.cpp).
struct Walk {
    bool analog = false;
    PadAnalog stick{};
};
std::map<gaddr, Walk> &walks() {
    static std::map<gaddr, Walk> m;
    return m;
}

// Both maps in save states: rollback goes back to a frame and runs it again,
// and the camera's follow (d012_camera.cpp) may read a walker's last walk
// before that frame's walk input has run. Without them a copy that went back
// would read the newest frame's walk, the other copy the frame's own.
struct PadSaved {
    std::map<gaddr, Stick> sticks;
    std::map<gaddr, Walk> walks;
};
const bool added_to_snapshots = (portablekit::snapshot::add(
                                     "analog stick", [] { return std::any(PadSaved{sticks(), walks()}); },
                                     [](const std::any &any) {
                                         const PadSaved &saved = std::any_cast<const PadSaved &>(any);
                                         sticks() = saved.sticks;
                                         walks() = saved.walks;
                                     }),
                                 true);

// ---- D012_TRACE_WALK -------------------------------------------------------------

// The wall clock in seconds (to the millisecond, within a day), at the start of
// each trace line: a scripted run's steps are matched to what they caused.
double trace_time() {
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    return static_cast<double>(std::chrono::duration_cast<std::chrono::milliseconds>(now).count() % 86400000) / 1000.0;
}

bool tracing_walk() {
    static const bool on = flag("D012_TRACE_WALK");
    return on;
}

// ---- D012_TRACE_FIGHTER ----------------------------------------------------------

// The battle's first fighter (the player's), once a frame at its pad's
// dead-zone call, when anything below changes: its current attack (the
// record at *(fighter+0x101C), its id and its debug name at +0x64;
// docs/research/battle-moveset.md), the logical buttons its pad holds (as of
// the last update), its position (when it moved 0.05) and its flags +0x5B0.
void trace_fighter(Guest *g, gaddr out) {
    static const bool on = flag("D012_TRACE_FIGHTER");
    if (!on) return;
    const gaddr battle = g_ld32(g, G_BATTLE);
    if (battle == 0u || (battle & 0x1FFFFFFFu) < 0x08800000u) return;
    const gaddr fighter = g_ld32(g, battle + BATTLE_FIGHTER0);
    if (fighter == 0u || (fighter & 0x1FFFFFFFu) < 0x08800000u) return;
    const gaddr pad = g_ld32(g, fighter + 0x5A0u);
    if (pad == 0u || (pad & 0x1FFFFFFFu) < 0x08800000u) return;
    if (g_ld32(g, pad + LOGICALPAD_SRC) + PAD_STICK != out) return;
    const gaddr attack = g_ld32(g, fighter + 0x101Cu);
    unsigned id = 0u;
    char name[17] = {};
    if (attack != 0u && (attack & 0x1FFFFFFFu) >= 0x08800000u) {
        id = g_ld8(g, attack) | (static_cast<unsigned>(g_ld8(g, attack + 1u)) << 8);
        for (int i = 0; i < 16; ++i) {
            const auto c = static_cast<char>(g_ld8(g, attack + 0x64u + static_cast<std::uint32_t>(i)));
            name[i] = (c >= 0x20 && c < 0x7F) ? c : (c == 0 ? '\0' : '?');
            if (c == 0) break;
        }
    }
    const std::uint32_t held_lo = g_ld32(g, pad + PAD_HELD), held_hi = g_ld32(g, pad + PAD_HELD + 4u);
    const auto rd = [g](gaddr address) {
        float v;
        std::memcpy(&v, g_ptr(g, address, 4), 4);
        return v;
    };
    const float x = rd(fighter + 0x30u), y = rd(fighter + 0x34u), z = rd(fighter + 0x38u);
    const std::uint32_t flags = g_ld32(g, fighter + WALKER_INPUT_FLAGS);
    static gaddr last_attack = 1u;
    static std::uint32_t last_lo = 1u, last_hi = 1u, last_flags = 1u;
    static float lx = 1e9f, ly = 1e9f, lz = 1e9f;
    const bool moved = std::fabs(x - lx) + std::fabs(y - ly) + std::fabs(z - lz) > 0.05f;
    if (attack == last_attack && held_lo == last_lo && held_hi == last_hi && flags == last_flags && !moved) return;
    last_attack = attack;
    last_lo = held_lo;
    last_hi = held_hi;
    last_flags = flags;
    lx = x;
    ly = y;
    lz = z;
    std::printf("[fighter] t=%.3f attack=%u %s held=%08X:%08X pos=(%.2f,%.2f,%.2f) flags=%08X\n", trace_time(), id,
                name[0] ? name : "-", held_hi, held_lo, static_cast<double>(x), static_cast<double>(y),
                static_cast<double>(z), flags);
}

float ldf(Guest *g, gaddr address) {
    float v;
    std::memcpy(&v, g_ptr(g, address, 4), 4);
    return v;
}

constexpr float kDegrees = 57.29577951f;

// A battle replay's clock (the recorder's +0xBDAC, the player's +0xBDE4), so
// a walk line of a battle and the same frame of its replay can be matched,
// rollback's second runs included.
std::uint32_t replay_clock(Guest *g, std::uint32_t field_offset) {
    const gaddr field = g_ld32(g, G_BATTLE);
    if (field == 0u || (field & 0x1FFFFFFFu) < 0x08800000u) return 0u;
    const gaddr replay = g_ld32(g, field + FIELD_REPLAY);
    if (replay == 0u || (replay & 0x1FFFFFFFu) < 0x08800000u) return 0u;
    return g_ld32(g, replay + field_offset);
}

void trace_walk(Guest *g, const CallState &in, bool used, const PadAnalog &analog) {
    static std::uint64_t calls = 0;
    if (++calls == 1u) {
        // Once: the pad's action map and the masks it is matched with.
        const gaddr pad = a(in, 2);
        std::printf("[walk] pad %08X vtable %08X map %08X; stick bits up %08X:%08X down %08X:%08X left %08X:%08X "
                    "right %08X:%08X; walk masks up %08X:%08X down %08X:%08X left %08X:%08X right %08X:%08X\n",
                    pad, g_ld32(g, pad + PAD_VTABLE), g_ld32(g, pad + LOGICALPAD_ACTION_MAP),
                    g_ld32(g, G_STICK_BIT_UP + 4u), g_ld32(g, G_STICK_BIT_UP), g_ld32(g, G_STICK_BIT_DOWN + 4u),
                    g_ld32(g, G_STICK_BIT_DOWN), g_ld32(g, G_STICK_BIT_LEFT + 4u), g_ld32(g, G_STICK_BIT_LEFT),
                    g_ld32(g, G_STICK_BIT_RIGHT + 4u), g_ld32(g, G_STICK_BIT_RIGHT), g_ld32(g, G_WM_MASK_UP + 4u),
                    g_ld32(g, G_WM_MASK_UP), g_ld32(g, G_WM_MASK_DOWN + 4u), g_ld32(g, G_WM_MASK_DOWN),
                    g_ld32(g, G_WM_MASK_LEFT + 4u), g_ld32(g, G_WM_MASK_LEFT), g_ld32(g, G_WM_MASK_RIGHT + 4u),
                    g_ld32(g, G_WM_MASK_RIGHT));
        const gaddr map = g_ld32(g, pad + LOGICALPAD_ACTION_MAP);
        for (gaddr row = map; map != 0u && row < map + 0x200u; row += 16u) {
            std::printf("[walk]   row phys %08X:%08X -> logical %08X:%08X\n", g_ld32(g, row + 4u), g_ld32(g, row),
                        g_ld32(g, row + 12u), g_ld32(g, row + 8u));
            if (g_ld32(g, row) == g_ld32(g, G_PAD_NO_BITS) && g_ld32(g, row + 4u) == g_ld32(g, G_PAD_NO_BITS + 4u))
                break;
        }
    }
    const gaddr out = a(in, 0), walker = a(in, 1), pad = a(in, 2);
    const gaddr src = g_ld32(g, pad + LOGICALPAD_SRC);
    const float ox = ldf(g, out), oz = ldf(g, out + 8u);
    const bool moving = ox != 0.0f || oz != 0.0f;
    static bool was_moving = false;
    // Every moving frame, and the first still one after.
    if (!moving && !was_moving) return;
    was_moving = moving;
    // A pad can have no source (an online battle paused): the trace reads none.
    const bool has_src = (src & 0x1FFFFFFFu) >= 0x08800000u;
    const float sx = has_src ? ldf(g, src + PAD_STICK) : 0.0f;
    const float sy = has_src ? ldf(g, src + PAD_STICK + 4u) : 0.0f;
    // The camera-space direction the walk took: the port's stick, or the
    // eight-way bits the function left in the walker's flags.
    float ix = analog.x, iy = analog.y;
    if (!used) {
        const std::uint8_t f0 = g_ld8(g, walker + WALKER_INPUT_FLAGS), f1 = g_ld8(g, walker + WALKER_INPUT_FLAGS + 1u);
        ix = (f1 & 2u) ? 1.0f : ((f1 & 1u) ? -1.0f : 0.0f);
        iy = (f0 & 0x80u) ? 1.0f : ((f0 & 0x40u) ? -1.0f : 0.0f);
    }
    const float stick_angle = std::atan2(-analog.y, analog.x) * kDegrees;
    // The other fighter's position: the lock-on camera aims from the walker
    // toward it, so it turns the walk too.
    gaddr foe = 0u;
    if (const gaddr battle = g_ld32(g, 0x089D6A10u); battle != 0u) {
        foe = g_ld32(g, battle + 0x38u) == walker ? g_ld32(g, battle + 0x3Cu) : g_ld32(g, battle + 0x38u);
        if ((foe & 0x1FFFFFFFu) < 0x08800000u) foe = 0u;
    }
    std::printf("[walk] t=%.3f %llu stick=%.1f deg %.2f game=(%.3f,%.3f|%.3f) input=%s %.1f deg -> world=(%.4f,%.4f) "
                "heading=%.1f pos=(%.3f,%.3f,%.3f) foe=(%.3f,%.3f,%.3f) walker=%08X "
                "battle=%08X(%08X,%08X state %u mode %u) clock=%u/%u %s\n",
                trace_time(), static_cast<unsigned long long>(calls), stick_angle, analog.magnitude, sx, sy,
                has_src ? ldf(g, src + PAD_STICK + 12u) : 0.0f, used ? "port" : "game",
                std::atan2(-iy, ix) * kDegrees, ox, oz,
                std::atan2(-oz, ox) * kDegrees, ldf(g, walker + 0x30u), ldf(g, walker + 0x34u),
                ldf(g, walker + 0x38u), foe ? ldf(g, foe + 0x30u) : 0.0f, foe ? ldf(g, foe + 0x34u) : 0.0f,
                foe ? ldf(g, foe + 0x38u) : 0.0f, walker, g_ld32(g, 0x089D6A10u),
                g_ld32(g, 0x089D6A10u) ? g_ld32(g, g_ld32(g, 0x089D6A10u) + 0x38u) : 0u,
                g_ld32(g, 0x089D6A10u) ? g_ld32(g, g_ld32(g, 0x089D6A10u) + 0x3Cu) : 0u,
                g_ld32(g, 0x089D6A10u) ? g_ld32(g, g_ld32(g, 0x089D6A10u) + 0x48u) : 0u,
                g_ld32(g, 0x089D6A10u) ? g_ld32(g, g_ld32(g, 0x089D6A10u) + 0x4Cu) : 0u,
                replay_clock(g, REPLAY_FRAME_TOTAL), replay_clock(g, REPLAY_PLAY_FRAME), g_walk_refusal);
}

void check_walk(Guest *g, const CallState &in, GuestRegs &);

void run_walk(Guest *g, const CallState &in, GuestRegs &) {
    if (verifying()) {
        PadAnalog analog{};
        if (walk_stick(g, a(in, 1), a(in, 2), analog) && analog.magnitude > 0.0f)
            verify_probe("wm_walk_input (stick pushed)", F_WM_WALK_INPUT, Returns::Nothing, check_walk, in,
                         args_of(in));
    }
    wm_walk_input(g, a(in, 0), a(in, 1), a(in, 2), a(in, 3), nullptr);
    walks()[a(in, 1)] = Walk{};
    if (tracing_walk()) {
        PadAnalog analog{};  // shown, not used
        (void)walk_stick(g, a(in, 1), a(in, 2), analog);
        trace_walk(g, in, false, analog);
    }
}

void run_walk_smooth(Guest *g, const CallState &in, GuestRegs &) {
    PadAnalog analog{};
    const bool used = walk_stick(g, a(in, 1), a(in, 2), analog);
    if (verifying() && analog.magnitude > 0.0f)
        verify_probe("wm_walk_input (stick pushed)", F_WM_WALK_INPUT, Returns::Nothing, check_walk, in, args_of(in));
    wm_walk_input(g, a(in, 0), a(in, 1), a(in, 2), a(in, 3), used ? &analog : nullptr);
    walks()[a(in, 1)] = Walk{used, used ? analog : PadAnalog{}};
    if (tracing_walk()) trace_walk(g, in, used && analog.magnitude > 0.0f, analog);
}

// The faithful walk for the differential test: no tracing, no port state.
void check_walk(Guest *g, const CallState &in, GuestRegs &) {
    wm_walk_input(g, a(in, 0), a(in, 1), a(in, 2), a(in, 3), nullptr);
}

// ---- D012_TRACE_PAD_CALLS ----------------------------------------------------------

bool tracing_calls() {
    static const bool on = flag("D012_TRACE_PAD_CALLS");
    return on;
}

const char *field_name(std::uint32_t field) {
    switch (field) {
    case PAD_HELD: return "held";
    case PAD_PRESSED: return "pressed";
    case PAD_RELEASED: return "released";
    default: return "repeat";
    }
}

// Every caller and mask once; with D012_TRACE_PAD_HITS=1 also each call
// that answers yes, at most every half second for a caller and mask.
void trace_test(const char *kind, std::uint32_t field, const CallState &in, std::uint32_t result) {
    static const bool hits = flag("D012_TRACE_PAD_HITS");
    if (hits && result != 0u) {
        static std::map<std::tuple<std::string, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t>, double>
            last;
        const double now = trace_time();
        double &when = last[{kind, field, ra(in), a(in, 2), a(in, 3)}];
        if (now - when > 0.5 || now < when) {
            when = now;
            std::printf("[hit] t=%.3f %s %s ra=%08X pad=%08X mask=%08X:%08X\n", now, kind, field_name(field), ra(in),
                        a(in, 0), a(in, 3), a(in, 2));
        }
    }
    static std::set<std::tuple<std::string, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t>> seen;
    if (!seen.insert({kind, field, ra(in), a(in, 2), a(in, 3)}).second) return;
    std::printf("[pad] t=%.3f %s %s ra=%08X pad=%08X mask=%08X:%08X -> %u\n", trace_time(), kind, field_name(field),
                ra(in), a(in, 0), a(in, 3), a(in, 2), result);
}

// A caller's stick when it changes, twenty thousand lines in all.
void trace_stick(const char *kind, Guest *g, const CallState &in) {
    static std::map<std::uint32_t, std::array<int, 4>> last;
    static int lines = 0;
    float v[4];
    std::memcpy(v, g_ptr(g, a(in, 0), 16), 16);
    std::array<int, 4> q{};
    for (int i = 0; i < 4; ++i) q[i] = static_cast<int>(std::lround(v[i] * 1000.0f));
    auto [it, inserted] = last.try_emplace(ra(in), q);
    if (!inserted && it->second == q) return;
    it->second = q;
    if (++lines > 20000) return;
    std::printf("[pad] t=%.3f %s stick ra=%08X pad=%08X dir=(%.3f,%.3f) len=%.3f\n", trace_time(), kind, ra(in),
                a(in, 1), v[0], v[1], v[3]);
}

template <std::uint32_t Field>
void run_logical_test(Guest *g, const CallState &in, GuestRegs &out) {
    out.v0 = logical_pad_test(g, a(in, 0), Field, a(in, 2), a(in, 3));
    if (tracing_calls()) trace_test("logical", Field, in, out.v0);
}
template <std::uint32_t Field>
void run_base_test(Guest *g, const CallState &in, GuestRegs &out) {
    out.v0 = pad_base_test(g, a(in, 0), Field, a(in, 2), a(in, 3));
    if (tracing_calls()) trace_test("base", Field, in, out.v0);
}
void run_logical_stick(Guest *g, const CallState &in, GuestRegs &) {
    logical_pad_get_stick(g, a(in, 0), a(in, 1));
    if (tracing_calls()) trace_stick("logical", g, in);
}
void run_base_stick(Guest *g, const CallState &in, GuestRegs &) {
    pad_base_get_stick(g, a(in, 0), a(in, 1));
    if (tracing_calls()) trace_stick("base", g, in);
}

const Override kAccessors[] = {
    {0x08871CFCu, "pad_base_held", Module::Main, Returns::Integer, run_base_test<PAD_HELD>},
    {0x08871D18u, "pad_base_pressed", Module::Main, Returns::Integer, run_base_test<PAD_PRESSED>},
    {0x08871D34u, "pad_base_released", Module::Main, Returns::Integer, run_base_test<PAD_RELEASED>},
    {0x08871D50u, "pad_base_repeat", Module::Main, Returns::Integer, run_base_test<PAD_REPEAT>},
    {0x08871D6Cu, "pad_base_get_stick", Module::Main, Returns::Nothing, run_base_stick},
    {0x08872740u, "logical_pad_held", Module::Main, Returns::Integer, run_logical_test<PAD_HELD>},
    {0x0887279Cu, "logical_pad_pressed", Module::Main, Returns::Integer, run_logical_test<PAD_PRESSED>},
    {0x088727F8u, "logical_pad_released", Module::Main, Returns::Integer, run_logical_test<PAD_RELEASED>},
    {0x08872854u, "logical_pad_repeat", Module::Main, Returns::Integer, run_logical_test<PAD_REPEAT>},
    {0x088728B0u, "logical_pad_get_stick", Module::Main, Returns::Nothing, run_logical_stick},
};

// The two the port changes. The dead zone's guest-visible behaviour is the
// game's either way (the port's stick is kept host-side); the walk takes the
// port's stick. The differential test checks the faithful versions.
const Override kSmooth[] = {
    {F_PAD_APPLY_DEAD_ZONE, "pad_apply_dead_zone", Module::Main, Returns::Integer64, run_dead_zone_smooth, true,
     nullptr, run_dead_zone},
    {F_WM_WALK_INPUT, "wm_walk_input", Module::BattleOverlay, Returns::Nothing, run_walk_smooth, true, nullptr,
     check_walk},
};
// The dead zone keeps the port's stick here too, for D012_TRACE_WALK to show.
const Override kFaithful[] = {
    {F_PAD_APPLY_DEAD_ZONE, "pad_apply_dead_zone", Module::Main, Returns::Integer64, run_dead_zone_smooth, true,
     nullptr, run_dead_zone},
    {F_WM_WALK_INPUT, "wm_walk_input", Module::BattleOverlay, Returns::Nothing, run_walk, true, nullptr,
     check_walk},
};

struct Install {
    Install() {
        std::vector<Override> wanted;
        const bool decompiled = flag("D012_DECOMP_PAD");
        if (decompiled || tracing_calls())
            for (const Override &o : kAccessors) wanted.push_back(o);
        if (smooth()) {
            for (const Override &o : kSmooth) wanted.push_back(o);
            std::printf("[pad] smooth stick on: radial dead zone %.2f (D012_NO_SMOOTH_STICK=1 for the game's)\n",
                        dead_zone());
        } else if (decompiled || tracing_walk()) {
            for (const Override &o : kFaithful) wanted.push_back(o);
        }
        add_overrides(wanted.data(), wanted.size(), !wanted.empty());
#if defined(PORTABLEKIT_HAS_RENDERER)
        portablekit::ui::add_controls_rows(&controls_rows);
#endif
    }
} install;

} // namespace

bool smooth_stick_on() { return smooth(); }

bool analog_in_battle() { return smooth() && in_battle_too(); }

bool analog_battle_setting() { return smooth() && analog_setting().load(); }

float stick_dead_zone() { return dead_zone(); }

bool analog_walker(std::uint32_t walker, PadAnalog *stick) {
    const auto found = walks().find(walker);
    if (found == walks().end() || !found->second.analog) return false;
    if (stick != nullptr) *stick = found->second.stick;
    return true;
}

} // namespace d012::decomp
