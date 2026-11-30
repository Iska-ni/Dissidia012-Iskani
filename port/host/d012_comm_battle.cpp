// Communication Mode battles on the port's lockstep (d012_comm_battle.hpp).
//
// The game's role-0 handler (main 0x0890D664, net = *(0x089D8364) + 0x10D8 in
// a0; docs/port/communication-mode.md 4.2) runs once a game frame from the
// network manager's task, just before the pad manager polls the raw pads.
// Each call it samples this PSP's pad, trades 16-bit words with the other
// fighter's PSP, and once both words for frame net+0x48 are in, writes both
// into the raw pads' injected samples (pad manager + i * 0x60 + 0x40, player i
// in slot i on both PSPs) and returns 0; otherwise it returns 1, and the
// battle waits.
//
// The override does the same with the port's link: this copy's whole pad for
// the frame goes to the other copy, and the call returns only once the other
// copy's is in, so it never returns 1 and the game's own wait (its pause
// and its 900-frame timeout) never runs. Both copies inject the same bytes,
// the sticks at full resolution and the right stick in the spare bytes 10
// and 11, as PortableKit's sceCtrl fills them. Every tenth frame it runs the
// game's own check value (main 0x0890CD90 -> the battle's callback), as the
// handler does, and compares it with the other copy's; a difference, or the
// other copy gone, ends the battle with the game's own error (quit flag,
// return 3).
//
// A spectator's handler (role 1, Group Battle's members who are not
// fighting: main 0x0890DF58) is the port's too: it takes both players' pads
// for the frame from the leading fighter's stream (d012_net.hpp, watch()),
// injects both as the fighters do, and compares its check value with theirs.
// The game's own spectator relay is not used. With no relay to stream through
// (online.battle_link set), a battle others watch stays on the game's own
// exchange, on every copy alike.
//
// Anything but a running battle stays the game's. When the game takes this
// PSP out of a battle (main 0x089072AC: the quit combo, a lost session), the
// link says so to the other copy, whose battle then ends with the game's error
// at once instead of after 10 s.
//
// MIT licence; see port/README.md.

#include "d012_comm_battle.hpp"

#include "d012_camera.hpp"
#include "d012_decomp_harness.hpp"
#include "d012_decomp_pad.hpp"
#include "d012_net.hpp"
#include "d012_rollback_delay.hpp"
#include "d012_rollback_ring.hpp"
#include "d012_source_hash.hpp"
#include "d012_stick_rest.hpp"
#include "d012_stick_round.hpp"

#include "adhoc/session.hpp"
#include "hle/hle_common.hpp"
#include "install/user_data.hpp"
#include "patched_edition.hpp"
#include "portablekit/hle_extension.hpp"
#include "snapshot.hpp"
#if defined(PORTABLEKIT_HAS_RENDERER)
#include "ui/ui.hpp"
#include "ui/widgets.hpp"
#endif

#include "psprecomp/runtime.hpp"

#include <algorithm>
#include <any>
#include <chrono>
#include <cmath>
#include <memory>
#include <optional>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>

namespace d012::comm_battle {
namespace {

namespace ext = portablekit::hle_extension;

constexpr std::uint32_t kHandler = 0x0890D664u;   // role 0's per-frame exchange (net)
constexpr std::uint32_t kWatchHandler = 0x0890DF58u;  // role 1's (a spectator's) per-frame handler (net)
constexpr std::uint32_t kCheckStep = 0x0890CD90u; // the check value of every tenth frame (net)
constexpr std::uint32_t kLeaveBattle = 0x089072ACu; // (session, flag): the raw pads back to this PSP's
constexpr std::uint32_t kSession = 0x089D8364u;   // -> the lobby session; net is at +0x10D8
constexpr std::uint32_t kSessionGroup = 0x1664u;  // the battle group's name, 8 digits
constexpr std::uint32_t kSessionNet = 0x10D8u;    // the battle's pad exchange (net)
constexpr std::uint32_t kPadManager = 0x089D6008u;
constexpr std::uint32_t kRawPadSize = 0x60u;
constexpr std::uint32_t kInjected = 0x40u;  // the injected SceCtrlData of a raw pad

// net fields
constexpr std::uint32_t kQuitFrame = 0x0Cu;
constexpr std::uint32_t kFlags = 0x10u;
constexpr std::uint32_t kChecks = 0x1Cu;     // {frame, value} x 4, oldest first
constexpr std::uint32_t kCheckCount = 0x3Cu;
constexpr std::uint32_t kRole = 0x40u;
constexpr std::uint32_t kLocal = 0x44u;      // this PSP's player
constexpr std::uint32_t kFrame = 0x48u;      // the frame applied next
constexpr std::uint32_t kPeerConfirmed = 0x4Cu + 0x50u;
constexpr std::uint32_t kSampled = 0x568u;
constexpr std::uint32_t kSpectators = 0x358u;  // the PSPs watching (Group Battle), fed by the game's relay
constexpr std::uint32_t kOpen = 1u;
constexpr std::uint32_t kRunning = 2u;
constexpr std::uint32_t kQuit = 4u;

constexpr std::uint32_t kSelect = 0x0001u;

// Rollback (net::battle::rollback_frames): a state saved as a battle frame's
// handler is about to run, so the game can go back to a frame whose guessed
// input was wrong and run on from it again, showing nothing until it is back
// where it was (ext::set_simulate_only). Only frames that may run on a guess
// are saved (d012_rollback_ring.hpp).
struct Rollback {
    RollbackRing<std::shared_ptr<portablekit::snapshot::State>> ring;
    std::optional<std::uint32_t> restore_to;  // asked for by the handler, done after it returns
    std::uint32_t rerun_until = 0;            // the live frame the frames run again lead back to
    std::map<std::uint32_t, std::uint32_t> checks;  // check values by frame, sent once the frame is certain
    std::uint64_t rollbacks = 0, rerun = 0, longest = 0, reported = 0;
    // Since the battle began: frames saved and not (their other input was in
    // as they began), live frames that ran on a guess, and goes back that
    // found no save of their own frame (never expected). `whole`: saves with
    // none before them (the battle's first), which copy all of RAM; they get a
    // line of their own and are left out of save_time.
    std::uint64_t saves = 0, skipped = 0, guessed = 0, earlier = 0, whole = 0;
    std::chrono::steady_clock::time_point reported_at{};
    std::chrono::steady_clock::duration restore_time{}, save_time{};
    // Since the battle began (4.1): the time from each restore until the game
    // is back at the frame it had reached, and live frames that began more
    // than kSlowFrame after the one before (a redo, a wait, or the machine).
    std::chrono::steady_clock::time_point redo_began{}, last_live{};
    std::chrono::steady_clock::duration redo_time{}, redo_longest{}, slowest{};
    std::uint64_t slow = 0;
    // Each go back and each late frame also gets a line of its own (4.1), at
    // most kEventLines a 900-frame stretch, saying when it came (seconds since
    // the battle's first frame), so it can be set against the once-a-second
    // [perf] lines around it, and what the time went on: since the last live
    // frame began, redoing frames, saving and the link (waits and holds).
    std::chrono::steady_clock::time_point started{};
    std::chrono::steady_clock::duration restore_last{}, redo_last{}, saving{}, linking{};
    std::uint32_t back_from = 0, back_to = 0;
    unsigned back_parts = 0u;
    std::uint32_t lines = 0, unshown = 0;
};

// A battle frame is 33 ms (30 a second). A frame shown a screen refresh late
// begins about 44 ms (90 Hz, the Steam Deck OLED) or 50 ms (60 Hz) after the
// one before.
constexpr std::chrono::milliseconds kSlowFrame{40};
constexpr std::uint32_t kEventLines = 20u;

double millis(std::chrono::steady_clock::duration d) {
    return std::chrono::duration<double, std::milli>(d).count();
}

// A go back or a late frame, on a line of its own while the stretch has room.
void event_line(Rollback &r, std::chrono::steady_clock::time_point at, const std::string &text) {
    if (r.lines >= kEventLines) {
        ++r.unshown;
        return;
    }
    ++r.lines;
    char when[32];
    std::snprintf(when, sizeof when, "%.2f", std::chrono::duration<double>(at - r.started).count());
    std::cout << "[comm-battle] " << when << " s in: " << text << std::endl;
}

std::string wrong_text(unsigned parts) {
    std::string text;
    const char *names[] = {"buttons", "left stick", "right stick", "mouse"};
    for (unsigned i = 0; i < 4u; ++i) {
        if ((parts & (1u << i)) == 0u) continue;
        if (!text.empty()) text += ", ";
        text += names[i];
    }
    return text.empty() ? "nothing noted" : text;
}

std::string one_place(double value) {
    char text[32];
    std::snprintf(text, sizeof text, "%.1f", value);
    return text;
}

std::string ms_text(std::chrono::steady_clock::duration d) { return one_place(millis(d)); }

Rollback &rollback() {
    static Rollback r;
    return r;
}

// How long this device takes to run a battle frame again, learned from its
// online battles and kept in the data folder (d012_rollback_delay.hpp): sent
// as each battle links, so the leading copy can set the input delay by it.
std::filesystem::path redo_file() { return portablekit::install::user_data_directory() / "rollback-redo.txt"; }

rollback_delay::RedoCost read_redo_cost() {
    try {
        std::ifstream in(redo_file(), std::ios::binary);
        if (in) {
            std::ostringstream text;
            text << in.rdbuf();
            if (const std::optional<rollback_delay::RedoCost> cost = rollback_delay::from_text(text.str())) return *cost;
        }
    } catch (const std::exception &) {
    }
    return rollback_delay::platform_guess();
}

// The battle code's figures for the battle's report to the server, if the
// player sends them (net::battle::report; netcode review 4.1).
std::string report_part(const Rollback &r, std::uint32_t frames) {
    const auto each = [](std::chrono::steady_clock::duration d, std::uint64_t n) {
        return n == 0u ? std::string("0") : one_place(millis(d) / static_cast<double>(n));
    };
    return "frames=" + std::to_string(frames) + " back=" + std::to_string(r.rollbacks) + " rerun=" +
           std::to_string(r.rerun) + " most_at_once=" + std::to_string(r.longest) + " ran_on_guess=" +
           std::to_string(r.guessed) + " redo_ms=" + one_place(millis(r.redo_time)) + " late=" +
           std::to_string(r.slow) + " longest_gap_ms=" + one_place(millis(r.slowest)) + " save_ms=" +
           each(r.save_time, r.saves - r.whole) + " restore_ms=" + each(r.restore_time, r.rollbacks);
}

// The battle that ends: what its frames run again teach.
void learn_redo_cost(const Rollback &r) {
    const rollback_delay::RedoCost before = read_redo_cost();
    const rollback_delay::RedoCost after = rollback_delay::learn(before, millis(r.redo_time), r.rerun);
    if (after.frames == before.frames && after.ms == before.ms) return;
    try {
        std::ofstream out(redo_file(), std::ios::binary | std::ios::trunc);
        out << rollback_delay::to_text(after);
        if (!out) throw std::runtime_error("not written");
    } catch (const std::exception &e) {
        std::cerr << "[comm-battle] " << redo_file().string() << ": " << e.what() << std::endl;
        return;
    }
    std::cout << "[comm-battle] a frame run again took " << one_place(millis(r.redo_time) / static_cast<double>(r.rerun))
              << " ms in this battle (" << r.rerun << " frames); this device now counts " << one_place(after.ms)
              << " ms, from " << after.frames << " frames" << std::endl;
}

struct State {
    bool linked = false;
    bool watching = false;  // a spectator on the leading fighter's stream
    bool unseen = false;    // a watcher skipping ahead (net::battle::Pads::unseen)
    bool decided = false;  // this battle's first frame chose the port's link or the game's exchange
    bool checked = false;  // this battle's first frame read whether the port's link is on (refresh_enabled)
    std::uint32_t frame = 0;  // the frame this link reached
    std::map<std::string, std::uint32_t> battles;  // battles per group, for the link's tag
};

State &state() {
    static State s;
    return s;
}

bool flag(const char *name) {
    const char *value = std::getenv(name);
    return value != nullptr && *value != '\0' && std::strcmp(value, "0") != 0;
}

void refresh_enabled();

// Whether the port's link is on, read again as each battle starts (this
// copy's first call of a battle's handler at frame 0): online play may be
// turned on after the game first called the handlers, as by the Network page's
// Host a session or Join after a try at going online without them.
void check_enabled_at_start(State &s, bool ours, std::uint32_t frame) {
    if (frame != 0u) s.checked = false;
    if (!ours || frame != 0u || s.checked) return;
    s.checked = true;
    refresh_enabled();
}

// The same 24 bits on every copy: the battle group's name, and how many
// battles this copy has begun in that group, fighting or watching (a party
// battle's fighters change from fight to fight, and every member runs each).
std::uint32_t tag_for(Guest *g) {
    const gaddr session = g_ld32(g, kSession);
    std::string group;
    for (std::uint32_t i = 0; session != 0u && i < 8u; ++i) {
        const char c = static_cast<char>(g_ld8(g, session + kSessionGroup + i));
        if (c == '\0') break;
        group += c;
    }
    const std::uint32_t ordinal = state().battles[group]++;
    std::uint32_t hash = 2166136261u;
    for (const char c : group) hash = (hash ^ static_cast<std::uint8_t>(c)) * 16777619u;
    return (hash + ordinal * 0x9E3779B1u) & 0xFFFFFFu;
}

// Ends the battle as the game ends one on a desync or a quit notice: its own
// error box on this PSP.
// A watcher's frames shown and heard again after a skip ahead, from the
// current moment on: the frames it ran unseen went past real time.
void seen_again() {
    State &s = state();
    if (!s.unseen) return;
    s.unseen = false;
    ext::set_simulate_only(false);
    ext::resync_real_time();
}

void quit(Guest *g, gaddr net, std::uint32_t frame, GuestRegs &out) {
    seen_again();
    g_st32(g, net + kFlags, g_ld32(g, net + kFlags) | kQuit);
    g_st32(g, net + kQuitFrame, frame);
    if (state().watching) net::battle::unwatch();
    else net::battle::close(frame);
    state().linked = false;
    state().watching = false;
    out.v0 = 3u;
}

void call_game(Guest *g, std::uint32_t handler, gaddr net, GuestRegs &out) {
    GuestRegs regs{};
    regs.a[0] = net;
    decomp::call_original(g, handler, regs);
    out.v0 = regs.v0;
}

void inject(Guest *g, int player, const input::Pad &pad) {
    const gaddr sample = g_ld32(g, kPadManager) + static_cast<std::uint32_t>(player) * kRawPadSize + kInjected;
    g_st32(g, sample, 0u);
    g_st32(g, sample + 4u, pad.buttons);
    g_st8(g, sample + 8u, pad.lx);
    g_st8(g, sample + 9u, pad.ly);
    g_st8(g, sample + 10u, pad.rx);
    g_st8(g, sample + 11u, pad.ry);
    for (std::uint32_t i = 12u; i < 16u; ++i) g_st8(g, sample + i, 0u);
}

// The main loop's frame pacing (main 0x08883F9C, its object at
// *0x089D69E0): +0x04 the pacing mode (1: the step is the vblanks that really
// passed; else a fixed one), +0x10 the vblanks a frame should take, +0x14
// those it took, +0x18 the step as a float. Logged when they change: a step
// that differs between two copies parts their battles.
void note_frame_step(Guest *g, std::uint32_t frame) {
    static std::uint32_t last_mode = ~0u, last_target = ~0u, last_taken = ~0u, lines = 0u;
    const gaddr pacing = g_ld32(g, 0x089D69E0u);
    if (pacing == 0u || lines >= 400u) return;
    const std::uint32_t mode = g_ld32(g, pacing + 0x04u);
    const std::uint32_t target = g_ld32(g, pacing + 0x10u);
    const std::uint32_t taken = g_ld32(g, pacing + 0x14u);
    if (mode == last_mode && target == last_target && taken == last_taken) return;
    last_mode = mode;
    last_target = target;
    last_taken = taken;
    ++lines;
    float step = 0.0f;
    std::memcpy(&step, g_ptr(g, pacing + 0x18u, 4u), 4u);
    std::cout << "[comm-battle] frame " << frame << ": pacing mode " << static_cast<std::int32_t>(mode) << ", "
              << taken << " vblanks taken of " << target << ", step " << step << std::endl;
}

// The pad manager's dead zone for the game's eight directions (+0x258, 100.0).
float game_dead_zone(Guest *g) {
    const gaddr manager = g_ld32(g, kPadManager);
    if (manager == 0u) return 100.0f;
    const std::uint32_t bits = g_ld32(g, manager + 0x258u);
    float value = 0.0f;
    std::memcpy(&value, &bits, 4u);
    return std::isfinite(value) ? value : 100.0f;
}

input::Pad sample_mine(Guest *g, int player) {
    const ext::SecondPad now = ext::first_pad_now();
    input::Pad mine;
    mine.connected = now.connected;
    mine.buttons = now.buttons;
    mine.extra = now.extra;
    mine.lx = now.analog_x;
    mine.ly = now.analog_y;
    mine.rx = now.right_x;
    mine.ry = now.right_y;
    camera::send_mouse(mine);
    if ((mine.extra & ext::kExtraR3) != 0u) mine.buttons |= kSelect;
    // A stick the battle reads as at rest goes out exactly at rest, so a nudge
    // that moves nothing is no wrong guess for the other copy
    // (d012_stick_rest.hpp), and a moving left stick as a fixed point for what
    // the battle reads from it (d012_stick_round.hpp). D012_NET_NO_REST=1 sends
    // the sticks as they are (a test switch; the two copies need not match).
    static const bool raw = flag("D012_NET_NO_REST");
    if (!raw) {
        stick_rest::Zones zones;
        zones.walk = decomp::stick_dead_zone();
        zones.game = game_dead_zone(g);
        zones.camera = net::battle::camera(player).dead_zone;
        zones.camera_on = camera::enabled();
        const stick_rest::Sticks rested = stick_rest::rest({mine.lx, mine.ly, mine.rx, mine.ry}, zones);
        const stick_round::Left left =
            stick_round::round_left(rested.lx, rested.ly, net::battle::camera(player).analog_walk,
                                    net::battle::stick_steps(), zones.walk, zones.game);
        mine.lx = left.x;
        mine.ly = left.y;
        mine.rx = rested.rx;
        mine.ry = rested.ry;
    }
    return mine;
}

// A battle frame with rollback: both pads at once, the other's guessed when it
// has not come, and back to the earliest frame whose guess turned out wrong.
void run_ahead(Guest *g, gaddr net, std::uint32_t frame, GuestRegs &out) {
    State &s = state();
    Rollback &r = rollback();
    const bool rerun = r.rerun_until != 0u && frame < r.rerun_until;
    if (!rerun && r.rerun_until != 0u) {
        // Back at the frame the game had reached: shown and heard again.
        r.rerun_until = 0u;
        ext::set_simulate_only(false);
        if (r.redo_began != std::chrono::steady_clock::time_point{}) {
            const auto back = std::chrono::steady_clock::now();
            const auto took = back - r.redo_began;
            r.redo_time += took;
            r.redo_longest = std::max(r.redo_longest, took);
            r.redo_began = {};
            r.redo_last += r.restore_last + took;
            event_line(r, back,
                       "went back from frame " + std::to_string(r.back_from) + " to frame " +
                           std::to_string(r.back_to) + " (" + std::to_string(r.back_from - r.back_to) +
                           (r.back_from - r.back_to == 1u ? " frame" : " frames") + " run again; the other's " + wrong_text(r.back_parts) + " guessed wrong): restoring " +
                           ms_text(r.restore_last) + " ms, redoing " + ms_text(took) + " ms");
        }
    }
    std::uint64_t certain = 0;
    if (!rerun) {
        if (const std::optional<net::battle::WrongGuess> wrong = net::battle::take_wrong_guess();
            wrong && wrong->frame < frame) {
            // Back to it once this call returns (after_dispatch): nothing of
            // this frame has run yet.
            r.restore_to = static_cast<std::uint32_t>(wrong->frame);
            r.rerun_until = frame;
            r.back_from = frame;
            r.back_to = static_cast<std::uint32_t>(wrong->frame);
            r.back_parts = wrong->parts;
            out.v0 = 0u;
            return;
        }
        certain = net::battle::confirmed();
        // How long since the last live frame began, redone frames included.
        const auto now = std::chrono::steady_clock::now();
        if (r.last_live != std::chrono::steady_clock::time_point{}) {
            const auto gap = now - r.last_live;
            if (gap > kSlowFrame) {
                ++r.slow;
                event_line(r, now,
                           "frame " + std::to_string(frame) + " began " + ms_text(gap) +
                               " ms after the one before: going back and redoing " + ms_text(r.redo_last) +
                               " ms, saving " + ms_text(r.saving) + " ms, the link " + ms_text(r.linking) +
                               " ms (the rest: the game, drawing and the screen's pace)");
            }
            r.slowest = std::max(r.slowest, gap);
        } else {
            r.started = now;
        }
        r.last_live = now;
        r.redo_last = {};
        r.saving = {};
        r.linking = {};
    }
    bool guessed = false;
    const int local = static_cast<int>(g_ld32(g, net + kLocal));
    const auto linking = std::chrono::steady_clock::now();
    const net::battle::Pads pads =
        net::battle::exchange_ahead(frame, rerun ? input::Pad{} : sample_mine(g, local), rerun, guessed);
    if (!rerun) r.linking += std::chrono::steady_clock::now() - linking;
    if (guessed && !rerun) ++r.guessed;
    if (pads.lost) {
        if (pads.left) std::cout << "[comm-battle] this copy's player left the battle at frame " << frame << std::endl;
        else std::cerr << "[comm-battle] the other fighter's copy is gone at frame " << frame << std::endl;
        ext::set_simulate_only(false);
        return quit(g, net, frame, out);
    }
    if (frame > 0u && frame % 10u == 0u) {
        g_call1(g, kCheckStep, net);
        const std::uint32_t count = g_ld32(g, net + kCheckCount);
        const gaddr newest = net + kChecks + (count - 1u) * 8u;
        if (count != 0u && g_ld32(g, newest) == frame) r.checks[frame] = g_ld32(g, newest + 4u);
    }
    // The check values of frames whose inputs are all certain: run with the
    // real inputs, so the two copies' must agree.
    for (auto it = r.checks.begin(); !rerun && it != r.checks.end() && it->first < certain;) {
        if (!net::battle::check(it->first, it->second)) {
            std::cerr << "[comm-battle] the two battles differ; it ends at frame " << frame << std::endl;
            ext::set_simulate_only(false);
            return quit(g, net, frame, out);
        }
        it = r.checks.erase(it);
    }
    for (int player = 0; player < 2; ++player) {
        inject(g, player, pads.player[player]);
        camera::linked_mouse(player, pads.player[player]);
    }
    if (!rerun) note_frame_step(g, frame);
    s.frame = frame + 1u;
    g_st32(g, net + kFrame, frame + 1u);
    g_st32(g, net + kSampled, frame + 1u);
    g_st32(g, net + kPeerConfirmed, frame);
    if (!rerun && frame >= r.reported + 900u) {
        const auto ms = [](std::chrono::steady_clock::duration d, std::uint64_t n) {
            return n == 0u ? 0.0 : std::chrono::duration<double, std::milli>(d).count() / static_cast<double>(n);
        };
        const auto now = std::chrono::steady_clock::now();
        if (r.reported_at != std::chrono::steady_clock::time_point{})
            std::cout << "[comm-battle] frames " << r.reported << "-" << frame << " in "
                      << std::chrono::duration_cast<std::chrono::milliseconds>(now - r.reported_at).count() << " ms"
                      << std::endl;
        r.reported_at = now;
        std::cout << "[comm-battle] rollback to frame " << frame << ": went back " << r.rollbacks << " times, "
                  << r.rerun << " frames run again, the most at once " << r.longest << "; " << r.guessed
                  << " frames ran on a guess; saved " << r.saves << " frames, skipped " << r.skipped
                  << " (the other's input was in), a save after the first " << ms(r.save_time, r.saves - r.whole)
                  << " ms, "
                  << ms(r.save_time, frame) << " ms a frame; a restore " << ms(r.restore_time, r.rollbacks) << " ms"
                  << "; redoing frames took " << ms(r.redo_time, 1u) << " ms in all, the longest "
                  << ms(r.redo_longest, 1u) << " ms; " << r.slow << " frames began over " << kSlowFrame.count()
                  << " ms after the one before, the longest gap " << ms(r.slowest, 1u) << " ms"
                  << (r.earlier != 0u ? "; went back to an earlier save " + std::to_string(r.earlier) + " times" : "")
                  << (r.unshown != 0u ? "; " + std::to_string(r.unshown) + " more lines of going back or late frames"
                                            " in these 900 frames not shown"
                                      : "")
                  << std::endl;
        // Where those 900 frames' saves and restores spent their time (4.4).
        const portablekit::snapshot::Profile p = portablekit::snapshot::take_profile();
        if (p.saves != 0u || p.restores != 0u) {
            const auto each = [](double ms, std::uint64_t n) {
                return n == 0u ? std::string("-") : one_place(ms / static_cast<double>(n));
            };
            std::cout << "[comm-battle] in these 900 frames, " << p.saves << " saves: RAM "
                      << each(p.save_ram_ms, p.saves) << " ms, VRAM " << each(p.save_vram_ms, p.saves)
                      << " ms, kernel " << each(p.save_kernel_ms, p.saves) << " ms, the rest "
                      << each(p.save_parts_ms, p.saves) << " ms each; " << p.restores << " restores: RAM "
                      << each(p.restore_ram_ms, p.restores) << " ms, VRAM " << each(p.restore_vram_ms, p.restores)
                      << " ms, kernel " << each(p.restore_kernel_ms, p.restores) << " ms, the rest "
                      << each(p.restore_parts_ms, p.restores) << " ms each";
            for (std::size_t i = 0; i < p.parts.size(); ++i)
                std::cout << (i == 0u ? "; the rest, in all: " : ", ") << p.parts[i].first << " "
                          << one_place(p.parts[i].second) << " ms";
            std::cout << "; RAM pieces of up to 64 KiB copied (of " << p.pieces << "): a save "
                      << each(static_cast<double>(p.save_copied), p.saves) << " on average, the most "
                      << p.save_copied_most << ", a restore " << each(static_cast<double>(p.restore_copied), p.restores)
                      << ", the most " << p.restore_copied_most << "; writes known by " << p.tracking;
            if (p.verified != 0u)
                std::cout << "; " << p.verified << " shared pieces checked, " << p.missed << " changed unreported";
            std::cout << std::endl;
        }
        r.reported = frame;
        r.lines = 0u;
        r.unshown = 0u;
    }
    out.v0 = 0u;
}

void run_handler(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    const gaddr net = in.gpr[4];
    const std::uint32_t flags = g_ld32(g, net + kFlags);
    State &s = state();
    const bool ours = (flags & (kOpen | kRunning)) == (kOpen | kRunning) && (flags & kQuit) == 0u &&
                      g_ld32(g, net + kRole) == 0u;
    const std::uint32_t frame = g_ld32(g, net + kFrame);
    check_enabled_at_start(s, ours, frame);
    if (!enabled()) {
        GuestRegs regs{};
        regs.a[0] = net;
        decomp::call_original(g, kHandler, regs);
        out.v0 = regs.v0;
        return;
    }
    if (frame != 0u) s.decided = false;
    if (ours && frame == 0u && !s.decided) {
        s.decided = true;
        s.watching = false;
        const std::uint32_t tag = tag_for(g);
        // A battle others watch (Group Battle's members who are not fighting)
        // goes to them on the leading fighter's stream, through the session
        // host's relay. Without one (online.battle_link) it stays on the game's
        // own exchange, which relays the fighters' pads to the watchers. Every
        // copy sees the same watchers and settings, so all choose alike.
        if (const std::uint32_t watching = g_ld32(g, net + kSpectators); watching != 0u) {
            std::cout << "[comm-battle] " << watching << (watching == 1u ? " copy watches" : " copies watch")
                      << " this battle"
                      << (net::battle::can_stream() ? ": they get the fighters' stream"
                                                     : ": it runs on the game's own exchange (no relay to stream through)")
                      << std::endl;
            if (!net::battle::can_stream()) {
                s.linked = false;
                return call_game(g, kHandler, net, out);
            }
        }
        // A new battle: its own link.
        rollback() = Rollback{};
        const rollback_delay::RedoCost redo = read_redo_cost();
        net::battle::set_redo_cost(redo.ms, redo.frames);
        const int player = static_cast<int>(g_ld32(g, net + kLocal));
        // This player's analog movement in battle, as the battle starts.
        net::battle::set_analog_walk(decomp::analog_battle_setting());
        s.linked = net::battle::open(player, tag);
        s.frame = 0u;
        camera::clear_linked_mouse();
        if (!s.linked) {
            std::cerr << "[comm-battle] no link to the other fighter's copy; the battle ends" << std::endl;
            // Why, before the game's own error box: the other copy differs, or
            // never answered.
            if (const std::string why = net::battle::why_not(); !why.empty()) net::battle::notice(why);
            return quit(g, net, 0u, out);
        }
    }
    if (!ours || !s.linked || frame != s.frame) {
        GuestRegs regs{};
        regs.a[0] = net;
        decomp::call_original(g, kHandler, regs);
        out.v0 = regs.v0;
        return;
    }
    if (net::battle::rollback_frames() != 0u) return run_ahead(g, net, frame, out);
    const ext::SecondPad now = ext::first_pad_now();
    input::Pad mine;
    mine.connected = now.connected;
    mine.buttons = now.buttons;
    mine.extra = now.extra;
    mine.lx = now.analog_x;
    mine.ly = now.analog_y;
    mine.rx = now.right_x;
    mine.ry = now.right_y;
    // The mouse in the pad sent, so both copies turn the camera by it.
    camera::send_mouse(mine);
    // R3 is the camera's recentre, SELECT, as on the port's own pad reads.
    if ((mine.extra & ext::kExtraR3) != 0u) mine.buttons |= kSelect;
    const net::battle::Pads pads = net::battle::exchange(frame, mine);
    if (pads.lost) {
        if (pads.left) std::cout << "[comm-battle] this copy's player left the battle at frame " << frame << std::endl;
        else std::cerr << "[comm-battle] the other fighter's copy is gone at frame " << frame << std::endl;
        return quit(g, net, frame, out);
    }
    // The game's check value for this frame, before its input goes in, as the
    // handler takes it.
    if (frame > 0u && frame % 10u == 0u) {
        g_call1(g, kCheckStep, net);
        const std::uint32_t count = g_ld32(g, net + kCheckCount);
        const gaddr newest = net + kChecks + (count - 1u) * 8u;
        if (count != 0u && g_ld32(g, newest) == frame && !net::battle::check(frame, g_ld32(g, newest + 4u))) {
            std::cerr << "[comm-battle] the two battles differ; it ends at frame " << frame << std::endl;
            return quit(g, net, frame, out);
        }
    }
    for (int player = 0; player < 2; ++player) {
        inject(g, player, pads.player[player]);
        camera::linked_mouse(player, pads.player[player]);
    }
    note_frame_step(g, frame);
    s.frame = frame + 1u;
    g_st32(g, net + kFrame, frame + 1u);
    g_st32(g, net + kSampled, frame + 1u);
    g_st32(g, net + kPeerConfirmed, frame);
    out.v0 = 0u;
}

// A spectator's frame on the port's stream: both pads as the leading fighter
// used them, the check value every tenth frame compared with theirs, and never
// the game's wait. The stream ending before this frame (a fighter left, or
// the stream stopped) ends the battle with the game's error, as the fighters'.
void run_watch(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    const gaddr net = in.gpr[4];
    const std::uint32_t flags = g_ld32(g, net + kFlags);
    State &s = state();
    const bool ours = (flags & (kOpen | kRunning)) == (kOpen | kRunning) && (flags & kQuit) == 0u &&
                      g_ld32(g, net + kRole) == 1u;
    const std::uint32_t frame = g_ld32(g, net + kFrame);
    check_enabled_at_start(s, ours, frame);
    if (!enabled()) return call_game(g, kWatchHandler, net, out);
    if (frame != 0u) s.decided = false;
    if (ours && frame == 0u && !s.decided) {
        s.decided = true;
        const std::uint32_t tag = tag_for(g);
        s.watching = false;
        s.linked = false;
        if (net::battle::can_stream()) {
            s.watching = net::battle::watch(tag);
            s.frame = 0u;
            camera::clear_linked_mouse();
            if (!s.watching) {
                std::cerr << "[comm-battle] cannot watch this battle; it ends" << std::endl;
                return quit(g, net, 0u, out);
            }
            std::cout << "[comm-battle] this copy watches the battle on the fighters' stream" << std::endl;
        } else {
            std::cout << "[comm-battle] this copy watches the battle on the game's own exchange" << std::endl;
        }
    }
    if (!ours || !s.watching || frame != s.frame) return call_game(g, kWatchHandler, net, out);
    const net::battle::Pads pads = net::battle::watch_frame(frame);
    if (pads.lost) {
        if (pads.left) std::cout << "[comm-battle] this copy's player stopped watching at frame " << frame << std::endl;
        else std::cout << "[comm-battle] the watched battle ends at frame " << frame << std::endl;
        if (const std::string why = net::battle::why_not(); !why.empty()) net::battle::notice(why);
        return quit(g, net, frame, out);
    }
    if (frame > 0u && frame % 10u == 0u) {
        g_call1(g, kCheckStep, net);
        const std::uint32_t count = g_ld32(g, net + kCheckCount);
        const gaddr newest = net + kChecks + (count - 1u) * 8u;
        if (count != 0u && g_ld32(g, newest) == frame && !net::battle::watch_check(frame, g_ld32(g, newest + 4u))) {
            std::cerr << "[comm-battle] this copy's battle differs from the fighters'; it ends at frame " << frame
                      << std::endl;
            return quit(g, net, frame, out);
        }
    }
    // Skipping ahead to the buffer: this frame run as fast as it can, not
    // shown or heard; the first frame after it shown again.
    if (pads.unseen && !s.unseen) {
        s.unseen = true;
        ext::set_simulate_only(true);
    } else if (!pads.unseen) {
        seen_again();
    }
    for (int player = 0; player < 2; ++player) {
        inject(g, player, pads.player[player]);
        camera::linked_mouse(player, pads.player[player]);
    }
    s.frame = frame + 1u;
    g_st32(g, net + kFrame, frame + 1u);
    out.v0 = 0u;
}

void run_leave_battle(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    State &s = state();
    seen_again();
    if (s.linked) {
        std::cout << "[comm-battle] this copy leaves the battle at frame " << s.frame << std::endl;
        net::battle::report(report_part(rollback(), s.frame));
        net::battle::close(s.frame);
        s.linked = false;
        learn_redo_cost(rollback());
    }
    if (s.watching) {
        std::cout << "[comm-battle] this copy leaves the watched battle at frame " << s.frame << std::endl;
        net::battle::unwatch();
        s.watching = false;
    }
    GuestRegs regs{};
    regs.a[0] = in.gpr[4];
    regs.a[1] = in.gpr[5];
    decomp::call_original(g, kLeaveBattle, regs);
    out.v0 = regs.v0;
}

// The PSP clocks a game can read. During a battle on the link, the first read
// from each place in the game's code is logged with the battle frame: a read
// the battle's outcome depends on would part two copies whose clocks differ.
struct ClockImport {
    const char *library;
    std::uint32_t nid;
    const char *name;
};
constexpr ClockImport kClocks[] = {
    {"ThreadManForUser", 0x369ED59Du, "sceKernelGetSystemTimeLow"},
    {"ThreadManForUser", 0x82BC5777u, "sceKernelGetSystemTimeWide"},
    {"ThreadManForUser", 0xDB738F35u, "sceKernelGetSystemTime"},
    {"sceRtc", 0x3F7AD767u, "sceRtcGetCurrentTick"},
    {"sceRtc", 0xE7C27D1Bu, "sceRtcGetCurrentClockLocalTime"},
    {"sceRtc", 0x4CFA57B0u, "sceRtcGetCurrentClock"},
    {"sceDisplay", 0x9C6EAAD7u, "sceDisplayGetVcount"},
    {"UtilsForUser", 0x27CC57F0u, "sceKernelLibcTime"},
    {"UtilsForUser", 0x71EC4271u, "sceKernelLibcGettimeofday"},
    {"UtilsForUser", 0x91E4F6A7u, "sceKernelLibcClock"},
};

// D012_CLOCK_OFFSET_S (a test switch): this copy's system time (the
// sceKernelGetSystemTime* reads) runs this many seconds ahead, as a copy
// started that much earlier would see it.
std::uint64_t clock_offset_us() {
    static const std::uint64_t offset = [] {
        const char *text = std::getenv("D012_CLOCK_OFFSET_S");
        return text != nullptr ? std::strtoull(text, nullptr, 10) * 1000000ull : 0ull;
    }();
    return offset;
}

void wrap_clock(portablekit::HleRegistrar &hle, const ClockImport &clock) {
    const portablekit::HleFunction previous = hle.bound_function(clock.library, clock.nid);
    if (!previous) return;
    const std::string name = clock.name;
    hle.bind(clock.library, clock.nid,
             [previous, name](psprecomp::Runtime &rt, psprecomp::AllegrexContext &ctx) {
                 const std::uint32_t caller = ctx.gpr[31];
                 const std::uint32_t argument = ctx.gpr[4];
                 previous(rt, ctx);
                 if (const std::uint64_t offset = clock_offset_us(); offset != 0u) {
                     if (name == "sceKernelGetSystemTimeLow") {
                         ctx.gpr[2] += static_cast<std::uint32_t>(offset);
                     } else if (name == "sceKernelGetSystemTimeWide") {
                         const std::uint64_t time =
                             (static_cast<std::uint64_t>(ctx.gpr[3]) << 32u | ctx.gpr[2]) + offset;
                         ctx.gpr[2] = static_cast<std::uint32_t>(time);
                         ctx.gpr[3] = static_cast<std::uint32_t>(time >> 32u);
                     } else if (name == "sceKernelGetSystemTime" && argument != 0u) {
                         auto &memory = rt.memory();
                         const std::uint64_t time =
                             (static_cast<std::uint64_t>(memory.load32(argument + 4u)) << 32u |
                              memory.load32(argument)) + offset;
                         memory.store32(argument, static_cast<std::uint32_t>(time));
                         memory.store32(argument + 4u, static_cast<std::uint32_t>(time >> 32u));
                     }
                 }
                 State &s = state();
                 if (!s.linked) return;
                 static std::map<std::uint32_t, bool> seen;
                 if (seen[caller]) return;
                 seen[caller] = true;
                 std::cout << "[comm-battle] " << name << " read by the game at " << std::hex << "0x" << caller
                           << std::dec << " (battle frame " << s.frame << ")" << std::endl;
             });
}

#if defined(PORTABLEKIT_HAS_RENDERER)
constexpr const char *kDelayKey = "online.input_delay";
constexpr const char *kAlwaysRelayKey = "online.always_relay";
constexpr const char *kRollbackKey = "online.rollback";
constexpr const char *kReportsKey = "online.battle_reports";

// A key of settings.ini, kept as PortableKit keeps its own; it leaves the
// port's keys alone.
void write_setting(const char *key, const std::string &value) {
    try {
        const std::filesystem::path dir = portablekit::install::user_data_directory();
        portablekit::install::SettingsEntries entries = portablekit::install::read_settings_file(dir);
        entries[key] = value;
        portablekit::install::write_settings_file(dir, entries);
    } catch (const std::exception &e) {
        std::cerr << "[comm-battle] settings.ini not written for " << key << ": " << e.what() << std::endl;
    }
}

// The Network page: the input delay of the battles this copy hosts (the
// listening copy's counts), kept in settings.ini as PortableKit keeps its
// own; it leaves this key alone. 0 is Auto, else 2 to 10 frames.
void network_rows() {
    namespace ui = portablekit::ui;
    static int frames = [] {
        const std::string text = net::setting("D012_NET_DELAY", kDelayKey);
        if (text.empty() || text == "auto") return 0;
        return std::clamp(std::atoi(text.c_str()), 2, 10);
    }();
    ui::section("Online battles");
    ui::RowOptions options;
    options.description = "How many frames pass between a button and the fighter acting, in online battles. Auto "
                          "sets it as the battle starts, from the connection and, with rollback, from how quickly "
                          "both players' devices correct a guess. More smooths a poor connection; fewer responds "
                          "sooner. When the two players' settings differ, the higher counts.";
    if (const char *text = std::getenv("D012_NET_DELAY"); text != nullptr && *text != '\0') {
        options.disabled = true;
        options.note = "Set by D012_NET_DELAY";
    }
    const std::string shown = frames == 0 ? "Auto" : std::to_string(frames) + " frames";
    if (const int step = ui::choice_row("Input delay", shown, options); step != 0) {
        // Auto, then 2 to 10: ten choices.
        const int index = ((frames == 0 ? 0 : frames - 1) + step + 10) % 10;
        frames = index == 0 ? 0 : index + 1;
        write_setting(kDelayKey, frames == 0 ? "auto" : std::to_string(frames));
    }

    // Always through the server: no direct battles, so neither player's game
    // learns the other's internet address (d012_net.hpp, battle::last_path).
    static bool always = [] {
        const std::string text = net::setting("D012_NET_ALWAYS_RELAY", kAlwaysRelayKey);
        return text == "1" || text == "true" || text == "on" || text == "yes";
    }();
    ui::RowOptions relay_options;
    relay_options.description = "Online battles go through the server even when the two games could reach each "
                                "other directly. The other player's game then never learns your internet address, but "
                                "the battle may need a frame more of input delay.";
    if (const char *text = std::getenv("D012_NET_ALWAYS_RELAY"); text != nullptr && *text != '\0') {
        relay_options.disabled = true;
        relay_options.note = "Set by D012_NET_ALWAYS_RELAY";
    }
    if (ui::toggle_row("Always through the server", always, relay_options)) {
        always = !always;
        write_setting(kAlwaysRelayKey, always ? "1" : "0");
    }

    // Rollback (net::battle::rollback_frames): on by default for Play online's
    // battles; "off" keeps every battle waiting for the other's input. Read
    // as each battle opens, so a change counts from the next battle.
    static bool rollback_on = [] {
        const std::string text = net::setting("D012_NET_ROLLBACK", kRollbackKey);
        return !(text == "off" || text == "0");
    }();
    ui::RowOptions rollback_options;
    rollback_options.description = "Play online battles go on at once with a guess of the other player's input, and "
                                   "correct it when the input arrives, so they need less input delay. Off waits for "
                                   "every input instead. When either player turns it off, the battle waits, with the "
                                   "input delay the connection needs.";
    if (const char *text = std::getenv("D012_NET_ROLLBACK"); text != nullptr && *text != '\0') {
        rollback_options.disabled = true;
        rollback_options.note = "Set by D012_NET_ROLLBACK";
    }
    if (ui::toggle_row("Rollback", rollback_on, rollback_options)) {
        rollback_on = !rollback_on;
        write_setting(kRollbackKey, rollback_on ? "auto" : "off");
    }

    // Battle reports (net::battle::report; netcode review 4.1): off unless
    // the player turns them on.
    static bool reports_on = [] {
        const std::string text = net::setting("D012_NET_BATTLE_REPORTS", kReportsKey);
        return text == "1" || text == "true" || text == "on" || text == "yes";
    }();
    ui::RowOptions report_options;
    report_options.description =
        "After each Play online battle, your game sends the server one line of numbers about how the connection "
        "went: the round trip, input delay, how often your game corrected a guess and how long that took, waits, "
        "your platform and the game's version. No address, nickname or button presses. It helps improve online "
        "play. Off unless you turn it on.";
    if (const char *text = std::getenv("D012_NET_BATTLE_REPORTS"); text != nullptr && *text != '\0') {
        report_options.disabled = true;
        report_options.note = "Set by D012_NET_BATTLE_REPORTS";
    }
    if (ui::toggle_row("Send diagnostic network battle logs to the server", reports_on, report_options)) {
        reports_on = !reports_on;
        write_setting(kReportsKey, reports_on ? "1" : "0");
    }
}

// The port's lines at the head of a saved network log: what both fighters'
// copies must share, the battle's port and input delay, and why the last
// battle could not start.
void network_log_lines(std::vector<std::string> &lines) {
    for (const auto &[what, value] : net::battle::must_match_items())
        lines.push_back("must match: " + what + " = " + (value.empty() ? "-" : value));
    const std::string delay = net::setting("D012_NET_DELAY", kDelayKey);
    const std::string always = net::setting("D012_NET_ALWAYS_RELAY", kAlwaysRelayKey);
    const std::string rollback = net::setting("D012_NET_ROLLBACK", kRollbackKey);
    const std::string reports = net::setting("D012_NET_BATTLE_REPORTS", kReportsKey);
    lines.push_back(std::string("analog movement in battle (this player's): ") +
                    (decomp::analog_battle_setting() ? "on" : "off"));
    lines.push_back("battle: UDP " + std::to_string(net::battle::port()) + ", input delay " +
                    (delay.empty() ? "auto" : delay) + ", rollback " + (rollback.empty() ? "auto" : rollback) +
                    ", always through the server " + (always.empty() ? "0" : always) + ", battle reports " +
                    (reports.empty() ? "0" : reports));
    if (const std::string path = net::battle::last_path(); !path.empty()) lines.push_back("last battle: " + path);
    if (const std::string why = net::battle::why_not(); !why.empty())
        lines.push_back("last battle that could not start: " + why);
}
#endif

struct Install {
    Install() {
        static const decomp::Override overrides[] = {
            {kHandler, "comm_battle_exchange", decomp::Module::Main, decomp::Returns::Integer, &run_handler},
            {kWatchHandler, "comm_battle_watch", decomp::Module::Main, decomp::Returns::Integer, &run_watch},
            {kLeaveBattle, "comm_battle_leave", decomp::Module::Main, decomp::Returns::Nothing, &run_leave_battle},
        };
        // Always in place: whether to use them is read when the game first
        // calls them (settings.ini cannot be read this early), and again as
        // each battle starts (check_enabled_at_start).
        decomp::add_overrides(overrides, sizeof overrides / sizeof overrides[0], true);
    }
} install_overrides;

bool g_enabled = false;
bool g_enabled_known = false;

// Reads the setting, and says so when it is first read or changes.
void refresh_enabled() {
    const bool value = net::battle::configured() && !flag("D012_NO_NET_BATTLE");
    if (value != g_enabled || !g_enabled_known) {
        if (value) std::cout << "[comm-battle] Communication Mode battles run on the port's link" << std::endl;
        else std::cout << "[comm-battle] Communication Mode battles run on the game's own exchange" << std::endl;
    }
    g_enabled = value;
    g_enabled_known = true;
}

} // namespace

bool enabled() {
    if (!g_enabled_known) refresh_enabled();
    return g_enabled;
}

// With D012_CLOCK_OFFSET_S, the peers' last-seen times move on with the
// system time, or the game finds every peer stale and drops it.
void wrap_peer_times(portablekit::HleRegistrar &hle) {
    constexpr std::uint32_t kPeerInfoSize = 152u;
    constexpr std::uint32_t kLastSeen = 144u;
    const auto shift = [](psprecomp::GuestMemory &memory, std::uint32_t entry) {
        const std::uint64_t seen =
            (static_cast<std::uint64_t>(memory.load32(entry + kLastSeen + 4u)) << 32u | memory.load32(entry + kLastSeen)) +
            clock_offset_us();
        memory.store32(entry + kLastSeen, static_cast<std::uint32_t>(seen));
        memory.store32(entry + kLastSeen + 4u, static_cast<std::uint32_t>(seen >> 32u));
    };
    // sceNetAdhocctlGetPeerInfo(mac*, size, info*)
    if (const portablekit::HleFunction info = hle.bound_function("sceNetAdhocctl", 0x8DB83FDCu)) {
        hle.bind("sceNetAdhocctl", 0x8DB83FDCu, [info, shift](psprecomp::Runtime &rt, psprecomp::AllegrexContext &ctx) {
            const std::uint32_t entry = ctx.gpr[6];
            info(rt, ctx);
            if (ctx.gpr[2] == 0u && entry != 0u) shift(rt.memory(), entry);
        });
    }
    // sceNetAdhocctlGetPeerList(length*, buffer*)
    if (const portablekit::HleFunction list = hle.bound_function("sceNetAdhocctl", 0xE162CB14u)) {
        hle.bind("sceNetAdhocctl", 0xE162CB14u, [list, shift](psprecomp::Runtime &rt, psprecomp::AllegrexContext &ctx) {
            const std::uint32_t length = ctx.gpr[4];
            const std::uint32_t buffer = ctx.gpr[5];
            list(rt, ctx);
            if (ctx.gpr[2] != 0u || length == 0u || buffer == 0u) return;
            const std::uint32_t count = rt.memory().load32(length) / kPeerInfoSize;
            for (std::uint32_t i = 0; i < count; ++i) shift(rt.memory(), buffer + i * kPeerInfoSize);
        });
    }
}

void install(portablekit::HleRegistrar &hle) {
    // The handler's own count of the battle's frames goes back with the game.
    portablekit::snapshot::add(
        "comm battle", [] { return std::any(state().frame); },
        [](const std::any &any) { state().frame = std::any_cast<std::uint32_t>(any); });
    psprecomp::set_runtime_pre_dispatch_hook(
        [](psprecomp::Runtime &rt, psprecomp::AllegrexContext &ctx, std::uint32_t pc, std::int32_t) {
            before_dispatch(rt, pc, ctx);
        });
    for (const ClockImport &clock : kClocks) wrap_clock(hle, clock);
    if (clock_offset_us() != 0u) wrap_peer_times(hle);
    // The release build's log is a file under Proton and Windows alike, and
    // a game closed from the system loses what is still buffered: unbuffered
    // whenever this copy is set up for network battles.
    if (net::battle::configured()) std::setvbuf(stdout, nullptr, _IONBF, 0);
    // A copy that hosts the session relays its battles: its router forwards
    // the battle port along with the server's.
    portablekit::adhoc_host_forward_also({true, net::battle::port()});
    net::battle::serve();
    // What both fighters' copies must share, or their battles part: the
    // program, mods that change the game (a mod's disc, from the System page's
    // Disc mod, by its identity; the mods folder holds music only, which may
    // differ), and the test switches that change how a fighter or a camera
    // moves. The right-stick camera's own settings may differ: each copy sends
    // its player's (d012_camera.cpp). The compiler counts too, but only where
    // it changes the game's maths: clang and GCC builds (Windows, and Linux's
    // GCC program with its clang game code) use the port's own sinf and the
    // rest (d012_math.cpp) and play each other, while MSVC cannot replace the C
    // runtime's (communication-mode.md, section 16).
    const auto env = [](const char *name) {
        const char *value = std::getenv(name);
        return std::string(value != nullptr ? value : "");
    };
    net::battle::must_match("the port's version", source_hash());
#if defined(_MSC_VER)
    net::battle::must_match("the compiler the port was built with", "MSVC " + std::to_string(_MSC_FULL_VER));
#else
    net::battle::must_match("the compiler the port was built with", "clang or GCC, with the port's own maths");
#endif
    // Empty for the game's own disc, as copies before disc mods send. The
    // edition began before the game's modules were installed (main.cpp).
    const std::string mod = portablekit::patched::identity();
    net::battle::must_match("mods that change the game", mod.empty() ? std::string() : "disc " + mod);
    if (!mod.empty()) std::cout << "[comm battle] battles only with copies playing this mod's disc" << std::endl;
    net::battle::must_match("the right-stick camera (D012_NO_RIGHT_STICK_CAMERA)", camera::enabled() ? "on" : "off");
    net::battle::must_match("the smooth stick (D012_NO_SMOOTH_STICK)", decomp::smooth_stick_on() ? "on" : "off");
    // Analog movement in battle is each player's own (Controls): each copy
    // sends its choice as a battle links and both walk each fighter by its
    // player's (d012_net.cpp, d012_decomp_pad.cpp), so it need not match.
    // The dead zone it starts past decides on which frame a half-pushed
    // fighter starts to walk, so both copies need the same one, whichever
    // player walks by the stick. Its exact value: two that print alike to a
    // few places still differ.
    char dead_zone[32];
    std::snprintf(dead_zone, sizeof dead_zone, "%.9g", static_cast<double>(decomp::stick_dead_zone()));
    net::battle::must_match("the stick's dead zone for analog walking (D012_STICK_DEAD_ZONE)", dead_zone);
    net::battle::must_match("the camera follow (D012_CAMERA_FOLLOW_DEADZONE)", env("D012_CAMERA_FOLLOW_DEADZONE"));
#if defined(PORTABLEKIT_HAS_RENDERER)
    portablekit::ui::add_network_rows(&network_rows);
    portablekit::ui::add_network_log_lines(&network_log_lines);
#endif
}

void before_dispatch(psprecomp::Runtime &rt, std::uint32_t pc, const psprecomp::AllegrexContext &ctx) {
    if (pc != kHandler || !state().linked || net::battle::rollback_frames() == 0u) return;
    const std::uint32_t frame = rt.memory().load32(ctx.gpr[4] + kFrame);
    if (frame != state().frame) return;
    Rollback &r = rollback();
    r.ring.resize(net::battle::rollback_frames() + 4u);
    // A frame that begins with the other's input in runs on it, never on a
    // guess, so the game never goes back to it (d012_rollback_ring.hpp). The
    // battle's first frame is saved all the same, so that every later save
    // copies only the memory that changed (the same header).
    // D012_NET_SAVE_ALL=1 saves every frame, as before (a test switch).
    static const bool save_all = flag("D012_NET_SAVE_ALL");
    const bool first = !r.ring.any_saved();
    if (!save_all && !first && net::battle::input_in(frame)) {
        r.ring.skip(frame);
        ++r.skipped;
        return;
    }
    const auto began = std::chrono::steady_clock::now();
    portablekit::snapshot::save_into(rt, r.ring.save(frame));
    const auto took = std::chrono::steady_clock::now() - began;
    ++r.saves;
    if (first) {
        // Its copy on a line of its own, kept out of the 900 frames' figures
        // and the battle's save time.
        ++r.whole;
        const portablekit::snapshot::Profile p = portablekit::snapshot::take_profile();
        std::cout << "[comm-battle] frame " << frame << " saved first, " << p.save_copied << " of " << p.pieces
                  << " RAM pieces copied (" << ms_text(took)
                  << " ms), so later saves copy only the memory that changed" << std::endl;
    } else {
        r.save_time += took;
    }
    // A live frame's save, for its late-frame line (a frame run again saves
    // as part of the redo).
    if (r.rerun_until == 0u || frame >= r.rerun_until) r.saving += took;
}

void after_dispatch(psprecomp::Runtime &rt) {
    Rollback &r = rollback();
    if (!r.restore_to) return;
    std::uint32_t to = *r.restore_to;
    r.restore_to.reset();
    const auto found = r.ring.find(to);
    if (!found || !*found->state) {
        std::cerr << "[comm-battle] frame " << to << " is too far back to run again; the battles may part"
                  << std::endl;
        r.rerun_until = 0u;
        return;
    }
    if (found->frame != to) {
        std::cerr << "[comm-battle] frame " << to << " was not saved; going back to frame " << found->frame
                  << " instead" << std::endl;
        ++r.earlier;
        to = found->frame;
        r.back_to = to;
    }
    const auto began = std::chrono::steady_clock::now();
    portablekit::snapshot::restore(rt, **found->state, true);
    r.redo_began = std::chrono::steady_clock::now();
    r.restore_last = r.redo_began - began;
    r.restore_time += r.restore_last;
    ext::set_simulate_only(true);
    ++r.rollbacks;
    r.rerun += r.rerun_until - to;
    r.longest = std::max<std::uint64_t>(r.longest, r.rerun_until - to);
}

bool active(Guest *g) {
    const State &s = state();
    if (!(s.linked && net::battle::open_now()) && !(s.watching && net::battle::watching())) return false;
    const gaddr session = g_ld32(g, kSession);
    if (session == 0u) return false;
    const gaddr net = session + kSessionNet;
    const std::uint32_t flags = g_ld32(g, net + kFlags);
    return (flags & (kOpen | kRunning)) == (kOpen | kRunning) && (flags & kQuit) == 0u &&
           g_ld32(g, net + kRole) == (s.watching ? 1u : 0u);
}

int local_player(Guest *g) {
    if (state().watching || !active(g)) return -1;
    return static_cast<int>(g_ld32(g, g_ld32(g, kSession) + kSessionNet + kLocal));
}

} // namespace d012::comm_battle
