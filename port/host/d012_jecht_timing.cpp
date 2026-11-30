// Jecht timing: when to press Bravery for Jecht Rush's strong hits. MIT
// licence; see port/README.md. docs/port/jecht-timing.md has the facts.
//
// The Cheats page's "Jecht timing" row (d012_cheats.cpp), on or off (the
// owner, 28 November: one level, the times and the live counter). It reads the
// game and writes nothing.
//
// Each game update (the game's pad read, sceCtrlReadBufferPositive, once per
// update, on the game thread), while the player's fighter is Jecht:
//
// - his current attack (char+0x101C) and its motion frame (char+0x1A8);
// - the follow-ups the game would take from that attack: the combo table
//   (objx `comb`, object data char+0x390, +0x8C) and the attack records
//   (+0x88), with the entries the game marked as on for him (the selector's
//   combo state, *0x08AB8388: +0x00 the table, +0x24 a 256-bit mask; every
//   entry until the game has marked any). The rules
//   (d012_jecht_timing_rules.hpp) give the strong window;
// - a charge's wind-up (char+0xD40 +0x04: the `chrg` record while Bravery is
//   held): no line then, as the punch only starts on release;
// - whether the punch landed (char+0x380 & 0x1000, or char+0x384 &
//   0x08000000; battle 0x08B2FD90), EX Mode (char+0x5B2 & 4), in which a
//   follow-up needs no hit;
// - a Bravery press (Circle) as the game read it, judged at the frame the
//   update then reaches;
// - when Square links an HP attack after two strong hits: the HP link window
//   (ranged event 0x37) in the current motion's event track (motion +0x94,
//   the motion at char+0x130; main 0x0882F30C hands it to the event walker
//   0x08828E94: +0x02 the ranged events' count, the events from +0x08, each
//   0x0C bytes and its arguments), for the motion's variant (byte +4 of the
//   motion table entry at motion +0x4C). Only Jecht's strong finishers have
//   one; the line shows Square's time then, and the first Square press is
//   judged as Circle's is (a second one counts for nothing in the game).
//
// That goes, under a lock, to lines drawn over the game
// (portablekit::ui::add_game_overlay) in the style of the battle's command
// guide, the top left lines such as "EX Core in play" and Lightning's
// "Press RB while holding LB to Change Paradigms!", under the guide's own:
// the HUD (FIELD +0x7A4) keeps the guide at +0xA8C, the player's half at
// +0x124 + 0x1C, its lines from +0x810, a line's sprite at +0x10 and the
// sprite's place (PSP pixels; y is the line's rule) at +0x10. The newest of
// the game's lines comes in at the top, y 39, and pushes the others down by
// 25, easing; ours follow the lowest.
//
// D012_TRACE_JECHT=1 logs each update's reading and, through an override of
// battle 0x08AB81E0 (the combo check; it only calls the original), each
// follow-up the game asks about. Facts: the battle manager is *(0x089D6A10),
// the player's fighter at +0x38; *(char+0x5A4) is the character record,
// whose first byte is the character (20, Jecht).
#include "d012_jecht_timing.hpp"

#include "d012_cheats.hpp"
#include "d012_decomp_harness.hpp"
#include "d012_jecht_timing_rules.hpp"
#include "hle/hle_common.hpp"
#include "psprecomp/runtime.hpp"

#if defined(PORTABLEKIT_HAS_RENDERER)
#include "d012_button_prompts.hpp"
#include "imgui.h"
#include "input/bindings.hpp"
#include "settings/settings.hpp"
#include "ui/ui.hpp"
#endif

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace d012::jecht_timing {
namespace {

namespace decomp = d012::decomp;
namespace jr = rules;

constexpr std::uint32_t kSceCtrlReadBufferPositive = 0x1F803938u;
constexpr std::uint32_t kComboCheck = 0x08AB81E0u;
constexpr std::uint32_t kComboState = 0x08AB8388u;
constexpr std::uint32_t kBattle = 0x089D6A10u;
constexpr std::uint32_t kPlayerFighter = 0x38u;
constexpr std::uint32_t kCharacter = 0x5A4u;
constexpr std::uint32_t kObjectData = 0x390u;
constexpr std::uint32_t kAttacks = 0x88u;
constexpr std::uint32_t kCombos = 0x8Cu;
constexpr std::uint32_t kAttackRecord = 0x74u;
constexpr std::uint32_t kAttackName = 0x64u;
constexpr std::uint32_t kAttack = 0x101Cu;
constexpr std::uint32_t kFrame = 0x1A8u;
constexpr std::uint32_t kMotion = 0x540u;
constexpr std::uint32_t kMotionFlags = 0x130u + 0x60u;
constexpr std::uint32_t kMotionEntry = 0x130u + 0x4Cu;  // the motion table entry; its variant at +4
constexpr std::uint32_t kMotionTrack = 0x130u + 0x94u;  // the motion's event track
constexpr std::uint32_t kCharge = 0xD40u;
constexpr std::uint32_t kState = 0x380u;
constexpr std::uint32_t kState2 = 0x384u;
constexpr std::uint32_t kExFlags = 0x5B2u;
constexpr std::uint32_t kCircle = 0x2000u;
constexpr std::uint32_t kSquare = 0x8000u;
constexpr std::uint32_t kHud = 0x7A4u;
constexpr std::uint32_t kGuide = 0xA8Cu;
constexpr std::uint32_t kGuideHalf = 0x124u + 0x1Cu;
constexpr std::uint32_t kGuideLines = 0x810u;
constexpr std::uint8_t kJecht = 20u;
// How long a press's verdict stays on the panel.
constexpr auto kVerdictTime = std::chrono::milliseconds(1500);

bool ram(std::uint32_t a) { return a >= 0x08800000u && a < 0x0A000000u; }

bool tracing() {
    static const bool on = [] {
        const char *v = std::getenv("D012_TRACE_JECHT");
        return v != nullptr && *v != '\0' && std::strcmp(v, "0") != 0;
    }();
    return on;
}

float as_float(std::uint32_t bits) {
    float f;
    std::memcpy(&f, &bits, sizeof f);
    return f;
}

// What the guide lines draw, from the game thread.
struct Shown {
    bool jecht = false;  // the player's fighter is Jecht, in a battle
    // When Jecht's motion clock last moved: it stands still while the game
    // is paused (whose menu still reads the pad) or loading.
    std::chrono::steady_clock::time_point moved{};
    // The lowest of the command guide's lines now (its rule's y, PSP
    // pixels), or 0 when it shows none.
    float guide_bottom = 0.0f;
    bool window = false;  // the current hit has a strong window (not while winding up)
    jr::Window window_ms{};
    jr::Window window_frames{};
    // The live counter: the last read's frame and step, when
    // it was, whether the clock moved at it, and the host time between reads.
    float frame = 0.0f;
    float step = 2.0f;
    bool moving = false;
    std::chrono::steady_clock::time_point read_at{};
    float read_interval_ms = 1000.0f / 30.0f;
    // A press during this hit: the counter stops at its time, in its colour.
    bool stopped = false;
    float stopped_ms = 0.0f;
    jr::Verdict stopped_verdict = jr::Verdict::OnTime;
    bool missed = false;  // the punch did not land, outside EX Mode: no follow-up
    // Square (the HP link): the current hit has a window for it, and the
    // line shows its time now (Circle's window has gone by). Its counter stops
    // at the first press, which decides: an early one spends the link.
    bool square = false;
    bool square_turn = false;
    jr::Window square_frames{};
    bool square_stopped = false;
    float square_stopped_ms = 0.0f;
    jr::Verdict square_stopped_verdict = jr::Verdict::OnTime;
    bool verdict = false;  // a press judged, shown until verdict_until
    enum class Press { Circle, Square } press = Press::Circle;  // whose verdict
    jr::Judgement judgement{};
    float press_ms = 0.0f;
    std::chrono::steady_clock::time_point verdict_until{};
};

std::mutex &shown_lock() {
    static std::mutex m;
    return m;
}
Shown &shown() {
    static Shown s;
    return s;
}

// The fighter's tables, read once per battle (keyed by where they are).
struct Tables {
    std::uint32_t combos = 0, attacks = 0;
    std::vector<jr::Entry> entries;
    std::vector<std::uint16_t> ids;      // the attack records' ids, in order
    std::vector<jr::Tier> tiers;         // and their tiers
    std::array<std::uint32_t, 8> marks{};  // entries the game marked as on, so far this battle
    bool marked = false;
};

struct Reading {
    std::uint32_t reads = 0;
    std::uint32_t buttons = 0;  // last read's
    std::uint16_t attack = jr::kNoAttack;
    std::uint32_t motion = 0;
    float frame = 0.0f;
    float step = 2.0f;  // the motion clock's last move in one update
    std::optional<jr::Window> window;  // frames, for `attack`
    std::uint32_t track = 0;           // the motion's event track
    std::optional<jr::Window> square;  // frames: Square's HP link window in this motion
    Tables tables;
    // When the last read was, and the host time between reads (smoothed).
    std::chrono::steady_clock::time_point last_read{};
    float interval_ms = 1000.0f / 30.0f;
    // trace
    std::uint32_t trace_frame = 0, trace_buttons = 0;
    std::uint16_t trace_attack = jr::kNoAttack;
    std::array<std::uint32_t, 8> trace_charge{};
    bool trace_any = false;
};

Reading &reading() {
    static Reading r;
    return r;
}

// The player's fighter while it is Jecht, else 0.
std::uint32_t jecht(const psprecomp::GuestMemory &m) {
    const std::uint32_t battle = m.load32(kBattle);
    if (!ram(battle)) return 0u;
    const std::uint32_t fighter = m.load32(battle + kPlayerFighter);
    if (!ram(fighter)) return 0u;
    const std::uint32_t character = m.load32(fighter + kCharacter);
    if (!ram(character) || m.load8(character) != kJecht) return 0u;
    return fighter;
}

void load_tables(const psprecomp::GuestMemory &m, Tables &t, std::uint32_t combos, std::uint32_t attacks) {
    t = Tables{};
    t.combos = combos;
    t.attacks = attacks;
    const std::uint32_t count = m.load32(attacks + 4u);
    for (std::uint32_t i = 0; i < count && i < 512u; ++i) {
        const std::uint32_t record = attacks + 8u + i * kAttackRecord;
        char name[17] = {};
        for (std::uint32_t c = 0; c < 16u; ++c) name[c] = static_cast<char>(m.load8(record + kAttackName + c));
        t.ids.push_back(m.load16(record));
        t.tiers.push_back(jr::tier_of_name(name));
    }
    const std::int16_t entries = static_cast<std::int16_t>(m.load16(combos + 2u));
    for (std::int16_t e = 0; e < entries && e < 256; ++e) {
        const std::uint32_t entry = combos + m.load32(combos + 4u + 4u * static_cast<std::uint32_t>(e));
        const std::int16_t stages = static_cast<std::int16_t>(m.load16(entry + 2u));
        jr::Entry out;
        for (std::int16_t s = 0; s < stages && s < 16; ++s) {
            const std::uint32_t stage = entry + 8u + 8u * static_cast<std::uint32_t>(s);
            out.stages.push_back(jr::Stage{m.load16(stage), static_cast<std::int16_t>(m.load16(stage + 2u)),
                                           static_cast<std::int16_t>(m.load16(stage + 4u))});
        }
        t.entries.push_back(std::move(out));
    }
}

// The entries the game marks as on when it works out the fighter's
// commands, gathered over the battle; until it has marked any, all count.
void gather_marks(const psprecomp::GuestMemory &m, Tables &t) {
    const std::uint32_t state = m.load32(kComboState);
    if (!ram(state) || m.load32(state) != t.combos) return;
    bool any = false;
    for (std::uint32_t i = 0; i < 8u; ++i) {
        const std::uint32_t word = m.load32(state + 0x24u + 4u * i);
        any = any || word != 0u;
        t.marks[i] |= word;
    }
    if (any && !t.marked) {
        t.marked = true;
        for (std::size_t e = 0; e < t.entries.size(); ++e)
            t.entries[e].enabled = (t.marks[e / 32u] >> (e % 32u) & 1u) != 0u;
    } else if (any) {
        for (std::size_t e = 0; e < t.entries.size(); ++e)
            t.entries[e].enabled = (t.marks[e / 32u] >> (e % 32u) & 1u) != 0u;
    }
}

std::optional<jr::Window> window_after(const Tables &t, std::uint16_t attack) {
    const auto order = [&](std::uint16_t a) {
        const auto it = std::find(t.ids.begin(), t.ids.end(), a);
        return it == t.ids.end() ? -1 : static_cast<int>(it - t.ids.begin());
    };
    const auto tier = [&](std::uint16_t a) {
        const int i = order(a);
        return i < 0 ? jr::kTierNone : t.tiers[static_cast<std::size_t>(i)];
    };
    const std::vector<jr::FollowUp> f = jr::follow_ups(t.entries, attack, order, tier);
    return jr::strong_window(f);
}

// An attack's tier by its record's name (LOW, MIDDLE, HIGH: a Rush hit).
jr::Tier tier_of(const Tables &t, std::uint16_t attack) {
    const auto it = std::find(t.ids.begin(), t.ids.end(), attack);
    return it == t.ids.end() ? jr::kTierNone : t.tiers[static_cast<std::size_t>(it - t.ids.begin())];
}

// The ranged events of the motion's event track (motion +0x94), as main
// 0x08828E94 walks them: the count at +0x02, the events from +0x08; an event
// is {u16 start, u16 end, u8 type, u8 argument count, u8 variant, u8 mode,
// u8 form, u8 costume, 2 bytes, the arguments}.
std::vector<jr::RangedEvent> ranged_events(const psprecomp::GuestMemory &m, std::uint32_t track) {
    std::vector<jr::RangedEvent> out;
    if (!ram(track)) return out;
    const std::uint32_t count = m.load8(track + 2u);
    std::uint32_t at = track + 8u;
    for (std::uint32_t i = 0; i < count && ram(at); ++i) {
        jr::RangedEvent e;
        e.start = m.load16(at);
        e.end = m.load16(at + 2u);
        e.type = m.load8(at + 4u);
        const std::uint32_t argc = m.load8(at + 5u);
        e.variant = m.load8(at + 6u);
        e.mode = m.load8(at + 7u);
        e.form = m.load8(at + 8u);
        e.costume = m.load8(at + 9u);
        for (std::uint32_t a = 0; a < argc && a < 4u; ++a) e.args[a] = m.load32(at + 0xCu + 4u * a);
        out.push_back(e);
        at += 0xCu + 4u * argc;
    }
    return out;
}

// Square's window in the fighter's current motion, for its variant.
std::optional<jr::Window> square_window_now(const psprecomp::GuestMemory &m, std::uint32_t fighter,
                                            std::uint32_t track) {
    const std::uint32_t entry = m.load32(fighter + kMotionEntry);
    const std::uint8_t variant = ram(entry) ? m.load8(entry + 4u) : 0u;
    const std::vector<jr::RangedEvent> events = ranged_events(m, track);
    return jr::square_window(events, variant);
}

void trace_update(const psprecomp::GuestMemory &m, std::uint32_t fighter, std::uint32_t buttons, std::uint32_t stick) {
    Reading &r = reading();
    const std::uint32_t frame = m.load32(fighter + kFrame);
    std::array<std::uint32_t, 8> charge{};
    for (std::uint32_t i = 0; i < 8u; ++i) charge[i] = m.load32(fighter + kCharge + 4u * i);
    if (r.trace_any && r.attack == r.trace_attack && frame == r.trace_frame && buttons == r.trace_buttons &&
        charge == r.trace_charge)
        return;
    r.trace_any = true;
    r.trace_attack = r.attack;
    r.trace_frame = frame;
    r.trace_buttons = buttons;
    r.trace_charge = charge;
    std::printf("[jecht] read %u attack %d frame %.2f flags60 %02X ex %d buttons %08X stick %04X motion %d charge",
                r.reads, r.attack == jr::kNoAttack ? -1 : static_cast<int>(r.attack), as_float(frame),
                m.load8(fighter + kMotionFlags), (m.load8(fighter + kExFlags) & 4u) != 0u ? 1 : 0, buttons, stick,
                static_cast<int>(static_cast<std::int16_t>(m.load16(fighter + kMotion))));
    for (const std::uint32_t word : charge) std::printf(" %08X", word);
    const std::uint32_t other = m.load32(m.load32(kBattle) + kPlayerFighter + 4u);
    if (ram(other)) {
        const float dx = as_float(m.load32(other + 0x80u)) - as_float(m.load32(fighter + 0x80u));
        const float dy = as_float(m.load32(other + 0x84u)) - as_float(m.load32(fighter + 0x84u));
        const float dz = as_float(m.load32(other + 0x88u)) - as_float(m.load32(fighter + 0x88u));
        std::printf(" dist %.1f dy %.1f hit %d", std::sqrt(dx * dx + dz * dz), dy,
                    (m.load32(fighter + kState) & 0x1000u) != 0u ? 1 : 0);
    }
    if (r.window) std::printf(" window %.0f-%.0f", r.window->begin, r.window->end);
    const std::uint32_t timer = m.load32(0x089D69E0u);
    std::printf(" dt %.3f ts %.3f %.3f", ram(timer) ? as_float(m.load32(timer + 0x18u)) : -1.0f,
                as_float(m.load32(fighter + 0x3BCu)), as_float(m.load32(fighter + 0x3C8u)));
    std::printf("\n");
    std::fflush(stdout);
}

void update(const psprecomp::GuestMemory &m, std::uint32_t buffer, std::uint32_t count) {
    Reading &r = reading();
    ++r.reads;
    const bool trace = tracing();
    if (!jecht_timing_on() && !trace) return;

    if (trace) {
        // Calibration: the command guide's lines (FIELD +0x7A4, +0xA8C, half
        // +0x124 + 0x1C, entries from +0x810), when they change.
        static std::string last;
        std::string now;
        const std::uint32_t field = m.load32(kBattle);
        const std::uint32_t hud = ram(field) ? m.load32(field + 0x7A4u) : 0u;
        if (ram(hud)) {
            const std::uint32_t half = hud + 0xA8Cu + 0x124u + 0x1Cu;
            std::uint32_t n = 0;
            for (std::uint32_t e = m.load32(half + 0x810u); ram(e) && n < 16u; e = m.load32(e), ++n) {
                const std::uint32_t sprite = m.load32(e + 0x10u);
                char text[96];
                std::snprintf(text, sizeof text, " [msg %u state %u x %.1f y %.1f flags %04X]", m.load32(e + 0x48u),
                              m.load32(e + 0xCu), ram(sprite) ? as_float(m.load32(sprite + 0x10u)) : -1.0f,
                              ram(sprite) ? as_float(m.load32(sprite + 0x14u)) : -1.0f,
                              ram(sprite) ? m.load16(sprite + 0x20u) : 0u);
                now += text;
            }
            const std::uint32_t frame_part = m.load32(half + 0x81Cu + 4u);
            if (ram(frame_part)) {
                char text[64];
                std::snprintf(text, sizeof text, " frame part x %.1f y %.1f", as_float(m.load32(frame_part + 0x10u)),
                              as_float(m.load32(frame_part + 0x14u)));
                now += text;
            }
        }
        if (now != last) {
            last = now;
            std::printf("[jecht] guide (read %u):%s\n", r.reads, now.c_str());
        }
    }
    const std::uint32_t fighter = jecht(m);
    std::uint32_t buttons = 0u, stick = 0x8080u;
    if (buffer != 0u) {
        const std::uint32_t last = buffer + (count - 1u) * 16u;
        buttons = m.load32(last + 4u);
        stick = static_cast<std::uint32_t>(m.load8(last + 8u)) << 8 | m.load8(last + 9u);
    }
    const bool pressed = (buttons & kCircle) != 0u && (r.buttons & kCircle) == 0u;
    const bool square_pressed = (buttons & kSquare) != 0u && (r.buttons & kSquare) == 0u;
    r.buttons = buttons;
    if (fighter == 0u) {
        const std::lock_guard<std::mutex> hold(shown_lock());
        shown().jecht = false;
        r.attack = jr::kNoAttack;
        return;
    }

    const std::uint32_t data = m.load32(fighter + kObjectData);
    const std::uint32_t combos = ram(data) ? m.load32(data + kCombos) : 0u;
    const std::uint32_t attacks = ram(data) ? m.load32(data + kAttacks) : 0u;
    if (ram(combos) && ram(attacks) && (combos != r.tables.combos || attacks != r.tables.attacks)) {
        load_tables(m, r.tables, combos, attacks);
        r.attack = jr::kNoAttack;
    }
    gather_marks(m, r.tables);

    const std::uint32_t record = m.load32(fighter + kAttack);
    const std::uint16_t attack = ram(record) ? m.load16(record) : jr::kNoAttack;
    const std::uint32_t motion = m.load16(fighter + kMotion);
    const float frame = as_float(m.load32(fighter + kFrame));
    if (attack == r.attack && motion == r.motion && frame > r.frame) r.step = frame - r.frame;
    const bool new_attack = attack != r.attack;
    if (new_attack) r.window = attack == jr::kNoAttack ? std::nullopt : window_after(r.tables, attack);
    const bool new_motion = attack != r.attack || motion != r.motion || frame < r.frame;
    const bool moved = new_motion || frame != r.frame;
    r.attack = attack;
    r.motion = motion;
    r.frame = frame;
    if (new_motion) r.step = 2.0f;
    // Square's window: from the motion's event track, for a Rush hit.
    const jr::Tier tier = attack == jr::kNoAttack ? jr::kTierNone : tier_of(r.tables, attack);
    const std::uint32_t track = m.load32(fighter + kMotionTrack);
    if (new_motion || track != r.track) {
        r.track = track;
        r.square = tier != jr::kTierNone ? square_window_now(m, fighter, track) : std::nullopt;
        if (trace && tier != jr::kTierNone)
            std::printf("[jecht] motion %u: track %08X, %zu ranged events, square %s\n", motion, track,
                        ranged_events(m, track).size(),
                        r.square ? (std::to_string(static_cast<int>(r.square->begin)) + "-" +
                                    (std::isinf(r.square->end) ? std::string("end")
                                                                : std::to_string(static_cast<int>(r.square->end))))
                                       .c_str()
                                 : "none");
    }
    const auto read_time = std::chrono::steady_clock::now();
    if (r.last_read != std::chrono::steady_clock::time_point{}) {
        const float gap = std::chrono::duration<float, std::milli>(read_time - r.last_read).count();
        if (gap > 2.0f && gap < 200.0f) r.interval_ms += (gap - r.interval_ms) * 0.2f;
    }
    r.last_read = read_time;

    float guide_bottom = 0.0f;
    {
        const std::uint32_t field = m.load32(kBattle);
        const std::uint32_t hud = ram(field) ? m.load32(field + kHud) : 0u;
        if (ram(hud)) {
            const std::uint32_t half = hud + kGuide + kGuideHalf;
            std::uint32_t n = 0;
            for (std::uint32_t e = m.load32(half + kGuideLines); ram(e) && n < 32u; e = m.load32(e), ++n) {
                const std::uint32_t sprite = m.load32(e + 0x10u);
                if (!ram(sprite)) continue;
                guide_bottom = std::max(guide_bottom, as_float(m.load32(sprite + 0x14u)));
            }
        }
    }
    const bool winding = ram(m.load32(fighter + kCharge + 4u));
    const bool ex = (m.load8(fighter + kExFlags) & 4u) != 0u;
    const bool landed = (m.load32(fighter + kState) & 0x1000u) != 0u || (m.load32(fighter + kState2) & 0x08000000u) != 0u;

    {
        const std::lock_guard<std::mutex> hold(shown_lock());
        Shown &s = shown();
        s.jecht = true;
        if (moved) s.moved = read_time;
        s.guide_bottom = guide_bottom;
        s.frame = frame;
        s.step = r.step;
        s.moving = moved;
        s.read_at = read_time;
        s.read_interval_ms = r.interval_ms;
        s.window = !winding && r.window.has_value();
        if (new_attack || !s.window) s.stopped = false;
        if (s.window) {
            s.window_ms = {jr::ms(r.window->begin), jr::ms(r.window->end)};
            s.window_frames = *r.window;
            s.missed = !ex && !landed && frame >= r.window->begin;
            if (pressed) {
                const float checked = jr::checked_frame(frame, r.step);
                s.verdict = true;
                s.press = Shown::Press::Circle;
                s.press_ms = jr::ms(checked);
                s.judgement = jr::judge(checked, *r.window);
                s.verdict_until = read_time + kVerdictTime;
                s.stopped = true;
                s.stopped_ms = s.press_ms;
                s.stopped_verdict = s.judgement.verdict;
                if (trace)
                    std::printf("[jecht] press at frame %.2f: %s %.0f ms\n", checked,
                                s.judgement.verdict == jr::Verdict::OnTime  ? "on time"
                                : s.judgement.verdict == jr::Verdict::Early ? "early"
                                                                            : "late",
                                s.judgement.ms_off);
            }
        } else {
            s.missed = false;
        }

        // Square: its line once Circle's window has gone by (a press made now
        // would be checked from frame + 2 steps), its counter, its first press.
        const bool rush = !winding && tier != jr::kTierNone;
        s.square = rush && r.square.has_value();
        if (new_motion) s.square_stopped = false;
        s.square_turn =
            s.square &&
            jr::square_turn(s.window ? r.window : std::optional<jr::Window>{}, r.square, frame + 2.0f * r.step);
        if (s.square) s.square_frames = *r.square;
        if (square_pressed && s.square && !s.square_stopped) {
            const float checked = jr::checked_frame(frame, r.step);
            s.verdict = true;
            s.press = Shown::Press::Square;
            s.press_ms = jr::ms(checked);
            s.judgement = jr::judge(checked, *r.square);
            s.verdict_until = read_time + kVerdictTime;
            s.square_stopped = true;
            s.square_stopped_ms = s.press_ms;
            s.square_stopped_verdict = s.judgement.verdict;
            if (trace)
                std::printf("[jecht] square at frame %.2f: %s\n", checked,
                            s.judgement.verdict == jr::Verdict::OnTime  ? "on time"
                            : s.judgement.verdict == jr::Verdict::Early ? "early"
                                                                        : "late");
        }
    }
    if (trace) trace_update(m, fighter, buttons, stick);
}

void run_combo_check(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    GuestRegs regs{};
    for (int i = 0; i < 8; ++i) regs.a[i] = in.gpr[4 + i];
    for (int i = 0; i < 4; ++i) regs.f[i] = in.fpr[12 + i];
    decomp::call_original(g, kComboCheck, regs);
    out.v0 = regs.v0;
    if (!tracing()) return;
    const std::uint32_t fighter = in.gpr[5], asked = in.gpr[6];
    if (!ram(fighter) || !ram(asked)) return;
    const std::uint32_t character = g_ld32(g, fighter + kCharacter);
    if (!ram(character) || g_ld8(g, character) != kJecht) return;
    const std::uint32_t record = g_ld32(g, fighter + kAttack);
    const int current = ram(record) ? static_cast<int>(static_cast<std::uint16_t>(g_ld16s(g, record))) : -1;
    std::printf("[jecht] check: current %d asked %u frame %.2f -> %s (read %u) ra %08X\n", current,
                static_cast<std::uint16_t>(g_ld16s(g, asked)), as_float(g_ld32(g, fighter + kFrame)),
                regs.v0 != 0u ? "accepted" : "no", reading().reads, in.gpr[31]);
    std::fflush(stdout);
}

struct Install {
    Install() {
        static const decomp::Override overrides[] = {
            {kComboCheck, "jecht_combo_check", decomp::Module::BattleOverlay, decomp::Returns::Integer,
             &run_combo_check},
        };
        decomp::add_overrides(overrides, sizeof overrides / sizeof overrides[0], tracing());
    }
} install_overrides;

#if defined(PORTABLEKIT_HAS_RENDERER)
// The command guide's layout, PSP pixels: the first line's rule at y 39, a
// line 25 below the one before, its text from x 12 with its middle 8.5 above
// the rule.
constexpr float kGuideFirst = 39.0f;
constexpr float kGuideStep = 25.0f;
constexpr float kGuideTextX = 12.0f;
constexpr float kGuideTextAbove = 8.5f;
constexpr float kGuideTextSize = 13.5f;

Shown copy_shown() {
    const std::lock_guard<std::mutex> hold(shown_lock());
    return shown();
}

std::string whole_ms(float ms) { return std::to_string(static_cast<int>(std::lround(ms))); }

// A piece of a line: text in a colour, or a button's box (Bravery's, Circle,
// or HP's, Square).
enum class Button { None, Circle, Square };
struct Piece {
    std::string text;
    ImU32 colour = 0;
    Button button = Button::None;
};
using Line = std::vector<Piece>;

constexpr ImU32 kWhite = IM_COL32(255, 255, 255, 255);
// The owner's colours (28 November): green on time, yellow early, red late.
constexpr ImU32 kGreen = IM_COL32(110, 235, 100, 255);
constexpr ImU32 kYellow = IM_COL32(255, 230, 50, 255);
constexpr ImU32 kRed = IM_COL32(255, 85, 85, 255);

ImU32 verdict_colour(jr::Verdict v) {
    switch (v) {
    case jr::Verdict::OnTime: return kGreen;
    case jr::Verdict::Early: return kYellow;
    case jr::Verdict::Late: return kRed;
    }
    return kWhite;
}

Piece text(std::string s, ImU32 colour = kWhite) { return Piece{std::move(s), colour, Button::None}; }
Piece box(Button b) { return Piece{"", kWhite, b}; }

// A PSP button (circle or square) as the game's prompts name it: a letter in
// a box, or "" for the PSP's symbol (drawn as a shape).
std::string button_name(Button b) {
    namespace pki = portablekit::input;
    const pki::ButtonPrompts prompts = current_button_prompts();
    const pki::FaceButton which = b == Button::Square ? prompts.square : prompts.circle;
    const auto face = [&](const char *south, const char *east, const char *west, const char *north) {
        switch (which) {
        case pki::FaceButton::South: return std::string(south);
        case pki::FaceButton::East: return std::string(east);
        case pki::FaceButton::West: return std::string(west);
        case pki::FaceButton::North: return std::string(north);
        }
        return std::string(east);
    };
    switch (prompts.style) {
    case pki::PromptStyle::Xbox: return face("A", "B", "X", "Y");
    case pki::PromptStyle::Nintendo: return face("B", "A", "Y", "X");
    case pki::PromptStyle::Keyboard: {
        const pki::Action action = b == Button::Square ? pki::Action::Square : pki::Action::Circle;
        const pki::Binding key = portablekit::settings::current().bindings[static_cast<std::size_t>(action)][0];
        return key == pki::kNone ? std::string() : pki::name(key);
    }
    default: return std::string();
    }
}

// A live counter's time and verdict: where a press made now would count
// against `window`, or, once the player pressed during this hit, where that
// press counted.
std::pair<float, jr::Verdict> live_counter(const Shown &s, std::chrono::steady_clock::time_point now, bool stopped,
                                           float stopped_ms, jr::Verdict stopped_verdict, jr::Window window) {
    if (stopped) return {stopped_ms, stopped_verdict};
    const float since = std::chrono::duration<float, std::milli>(now - s.read_at).count() / s.read_interval_ms;
    const float frame = jr::live_frame(s.frame, s.step, since, s.moving);
    return {jr::ms(frame), jr::judge(frame, window).verdict};
}

// The lines to show, the top one first; empty: nothing. The aim has the live
// counter after it.
std::vector<Line> guide_lines(const Shown &s) {
    std::vector<Line> lines;
    if (!s.jecht) return lines;
    const auto now = std::chrono::steady_clock::now();
    if (s.square_turn) {
        // The HP link after two strong hits.
        Line l{text("Press "), box(Button::Square), text(" at "),
               text(whole_ms(jr::ms(s.square_frames.begin)) + "-" + whole_ms(jr::ms(s.square_frames.end)) + " ms",
                    kGreen)};
        const auto [ms, verdict] = live_counter(s, now, s.square_stopped, s.square_stopped_ms, s.square_stopped_verdict,
                                                s.square_frames);
        l.push_back(text("    "));
        l.push_back(text(whole_ms(ms) + " ms", verdict_colour(verdict)));
        lines.push_back(std::move(l));
    } else if (s.window) {
        if (s.missed) {
            lines.push_back(Line{text("Missed", kRed), text(": no follow-up")});
        } else {
            Line l{text("Press "), box(Button::Circle), text(" at "),
                   text(whole_ms(s.window_ms.begin) + "-" + whole_ms(s.window_ms.end) + " ms", kGreen)};
            const auto [ms, verdict] = live_counter(s, now, s.stopped, s.stopped_ms, s.stopped_verdict, s.window_frames);
            l.push_back(text("    "));
            l.push_back(text(whole_ms(ms) + " ms", verdict_colour(verdict)));
            lines.push_back(std::move(l));
        }
    }
    if (s.verdict && now < s.verdict_until) {
        // Square's verdicts start with its button, to tell them from Circle's.
        Line l;
        if (s.press == Shown::Press::Square) {
            l.push_back(box(Button::Square));
            l.push_back(text(" "));
        }
        const ImU32 colour = verdict_colour(s.judgement.verdict);
        l.push_back(text(whole_ms(s.press_ms) + " ms: "));
        switch (s.judgement.verdict) {
        case jr::Verdict::OnTime: l.push_back(text("on time", colour)); break;
        case jr::Verdict::Early: l.push_back(text(whole_ms(s.judgement.ms_off) + " ms early", colour)); break;
        case jr::Verdict::Late: l.push_back(text(whole_ms(s.judgement.ms_off) + " ms late", colour)); break;
        }
        lines.push_back(std::move(l));
    }
    return lines;
}

bool guide_visible() {
    const Shown now = copy_shown();
    // Shown while the fight runs: Jecht's clock moved in the last 150 ms.
    const bool running = std::chrono::steady_clock::now() - now.moved < std::chrono::milliseconds(150);
    return running && jecht_timing_on() && !guide_lines(now).empty();
}

void guide_draw() {
    const Shown now = copy_shown();
    const std::vector<Line> lines = guide_lines(now);
    if (lines.empty()) return;
    const portablekit::ui::GamePicture picture = portablekit::ui::game_picture();
    const float sx = picture.width / 480.0f;
    const float sy = picture.height / 272.0f;
    const auto at = [&](float x, float y) { return ImVec2(picture.left + x * sx, picture.top + y * sy); };
    ImDrawList *draw = ImGui::GetForegroundDrawList();
    ImFont *font = portablekit::ui::game_text_font();
    const float size = kGuideTextSize * sy;
    const float outline = std::max(1.0f, 0.8f * sy);
    const std::string circle_name = button_name(Button::Circle);
    const std::string square_name = button_name(Button::Square);

    // Ours go under the game's lines, or in the first row.
    float rule = now.guide_bottom > 0.0f ? now.guide_bottom + kGuideStep : kGuideFirst;
    for (const Line &line : lines) {
        const float middle = rule - kGuideTextAbove;
        float x = picture.left + kGuideTextX * sx;
        const float top = at(0.0f, middle).y - size * 0.5f;
        for (const Piece &piece : line) {
            if (piece.button != Button::None) {
                // The game's button box: grey, a light edge, the name or the
                // PSP's symbol (a red circle, a pink square).
                const std::string &button = piece.button == Button::Square ? square_name : circle_name;
                const float h = size * 0.95f;
                const float label = button.empty() ? 0.0f : font->CalcTextSizeA(size * 0.8f, 1.0e9f, 0.0f, button.c_str()).x;
                const float w = std::max(h, label + size * 0.45f);
                const ImVec2 a(x, top + (size - h) * 0.5f), b(x + w, top + (size + h) * 0.5f);
                draw->AddRectFilled(a, b, IM_COL32(70, 72, 90, 235), h * 0.22f);
                draw->AddRect(a, b, IM_COL32(220, 222, 235, 255), h * 0.22f, 0, std::max(1.0f, 0.35f * sy));
                const ImVec2 mid((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
                if (button.empty() && piece.button == Button::Square) {
                    const float r = h * 0.24f;
                    draw->AddRect(ImVec2(mid.x - r, mid.y - r), ImVec2(mid.x + r, mid.y + r), IM_COL32(255, 140, 215, 255),
                                  0.0f, 0, std::max(1.5f, 0.6f * sy));
                } else if (button.empty()) {
                    draw->AddCircle(mid, h * 0.28f, IM_COL32(255, 120, 130, 255), 24, std::max(1.5f, 0.6f * sy));
                } else {
                    const ImVec2 t(x + (w - label) * 0.5f, top + size * 0.1f);
                    draw->AddText(font, size * 0.8f, t, kWhite, button.c_str());
                }
                x += w;
                continue;
            }
            const ImVec2 t(x, top);
            // The game's thick dark edge: two rings of offset copies.
            for (const float ring : {0.5f, 1.0f})
                for (int dx = -1; dx <= 1; ++dx)
                    for (int dy = -1; dy <= 1; ++dy)
                        if (dx != 0 || dy != 0)
                            draw->AddText(font, size, ImVec2(t.x + dx * outline * ring, t.y + dy * outline * ring),
                                          IM_COL32(40, 40, 48, 255), piece.text.c_str());
            // Twice, a little apart: as bold as the game's face.
            draw->AddText(font, size, t, piece.colour, piece.text.c_str());
            draw->AddText(font, size, ImVec2(t.x + 0.3f * sx, t.y), piece.colour, piece.text.c_str());
            x += font->CalcTextSizeA(size, 1.0e9f, 0.0f, piece.text.c_str()).x;
        }
        // The rule under the line, as the guide's: pink, fading to the right.
        const float end = std::max(x + 40.0f * sx, picture.left + 270.0f * sx);
        const ImVec2 r0 = at(0.0f, rule - 0.5f), r1(end, at(0.0f, rule + 0.5f).y);
        draw->AddRectFilledMultiColor(r0, r1, IM_COL32(255, 110, 170, 210), IM_COL32(255, 110, 170, 0),
                                      IM_COL32(255, 110, 170, 0), IM_COL32(255, 110, 170, 210));
        rule += kGuideStep;
    }
}
#endif

} // namespace

void install(portablekit::HleRegistrar &hle) {
    static bool installed = false;
    if (installed) return;
    installed = true;
    const portablekit::HleFunction previous = hle.bound_function("sceCtrl", kSceCtrlReadBufferPositive);
    if (!previous) {
        std::fprintf(stderr, "[jecht] sceCtrlReadBufferPositive is not bound; no Jecht timing\n");
        return;
    }
    if (tracing()) std::printf("[jecht] tracing Jecht's attacks\n");
    hle.bind("sceCtrl", kSceCtrlReadBufferPositive, [previous](psprecomp::Runtime &rt, psprecomp::AllegrexContext &ctx) {
        const std::uint32_t buffer = ctx.gpr[4];
        const std::uint32_t count = ctx.gpr[5] < 1u ? 1u : (ctx.gpr[5] > 64u ? 64u : ctx.gpr[5]);
        previous(rt, ctx);
        update(rt.memory(), buffer, count);
    });
#if defined(PORTABLEKIT_HAS_RENDERER)
    portablekit::ui::add_game_overlay(&guide_visible, &guide_draw);
#endif
}

} // namespace d012::jecht_timing
