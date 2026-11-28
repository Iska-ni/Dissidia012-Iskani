// Dissidia 012's own HLE additions and diagnostics, reached through the
// profile's hooks. MIT licence; see port/README.md.

#include "d012_android_import.hpp"
#include "d012_bgm_playlist.hpp"
#include "d012_bloom.hpp"
#include "d012_camera.hpp"
#include "d012_comm_battle.hpp"
#include "d012_data_install.hpp"
#include "d012_dialogs.hpp"
#include "d012_disc_mod.hpp"
#include "d012_discord.hpp"
#include "d012_dlc.hpp"
#include "d012_dlc_packs.hpp"
#include "d012_hle.hpp"
#include "d012_input.hpp"
#include "d012_jecht_timing.hpp"
#include "d012_math_check.hpp"
#include "d012_model_memory.hpp"
#include "d012_mod_abilities.hpp"
#include "d012_mods.hpp"
#include "d012_original_moves_feature.hpp"
#include "d012_replay.hpp"
#include "d012_rollback.hpp"
#include "d012_skill_pages.hpp"
#include "d012_sync.hpp"
#include "d012_test_switches.hpp"
#include "d012_updates.hpp"
#include "d012_versus.hpp"
#include "d012_voices.hpp"

#include "hle/hle_common.hpp"
#include "patched_edition.hpp"
#include "profile.hpp"

#include "psprecomp/common.hpp"
#include "psprecomp/elf32.hpp"
#include "psprecomp/runtime.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace d012 {
namespace {

using portablekit::arg;
using portablekit::kernel;
using psprecomp::AllegrexContext;
using psprecomp::Runtime;

// The overlay window (the profile's overlay_slots).
constexpr std::uint32_t kOverlayBase = 0x089DD4C0u;
constexpr std::uint32_t kOverlayEnd = 0x08B62F70u;

// D012_DUMP_SLOT=N writes the overlay window to D012_DUMP_SLOT_DIR (default
// the working directory) at the game's Nth vblank wait, as
// overlay_window_<N>.bin. tools/port/overlay_meta.py --check compares it with
// an overlay ELF to find the bytes the game writes into a loaded overlay,
// which the overlay's identity hash must leave out.
void dump_overlay_window(Runtime &rt, unsigned long frame) {
    const char *directory = portablekit::env("DUMP_SLOT_DIR");
    const std::filesystem::path dir = directory != nullptr && *directory != '\0' ? directory : ".";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    const std::filesystem::path path = dir / ("overlay_window_" + std::to_string(frame) + ".bin");
    std::ofstream out(path, std::ios::binary);
    for (std::uint32_t address = kOverlayBase; address < kOverlayEnd; ++address) {
        const char byte = static_cast<char>(rt.memory().load8(address));
        out.write(&byte, 1);
    }
    std::cout << "[d012] overlay window at vblank wait " << frame << " -> " << path.string() << "\n";
}

void wrap_vblank_waits(portablekit::HleRegistrar &hle) {
    const char *text = portablekit::env("DUMP_SLOT");
    if (text == nullptr) return;
    const unsigned long at = std::strtoul(text, nullptr, 0);
    // sceDisplayWaitVblankStartCB and sceDisplayWaitVblankStart.
    for (const std::uint32_t nid : {0x46F186C3u, 0x984C27E7u}) {
        const portablekit::HleFunction previous = hle.bound_function("sceDisplay", nid);
        if (!previous) continue;
        hle.bind("sceDisplay", nid, [previous, at](Runtime &rt, AllegrexContext &ctx) {
            static unsigned long waits = 0;
            if (++waits == at) dump_overlay_window(rt, waits);
            previous(rt, ctx);
        });
    }
}

} // namespace

void register_extra_hle(portablekit::HleRegistrar &hle) {
    // Before anything is allocated, so the game's blocks are where they are
    // in 32 MiB (d012_model_memory.cpp). Not while a disc mod plays (PortableKit
    // opened it before this runs, from settings.ini or its test switches): a
    // mod that asks for the larger memory (Emendatus) takes its own blocks from
    // it, and the port's uses of it (bigger models, Bartz's original moves) are
    // for the game's own disc.
    if (!portablekit::patched::active()) model_memory::reserve();
    register_suppreacc(hle);
    // The game's Data Install, off: an install on the memory stick left
    // unread, and choosing it answered with a notice (d012_data_install.cpp).
    data_install::install(hle);

    // The development kit's GPI switches; a retail console reads 0. The game
    // reads them once at boot (main:0x08860D94).
    hle.add("UtilsForUser", "sceKernelGetGPI", [](Runtime &, AllegrexContext &ctx) { kernel().finish(ctx, 0u); });

    // libfont calls PortableKit does not answer, made by the game's font
    // set-up (main:0x08881B18..0x08881BE0). PortableKit serves one font, the
    // host's, at index 0 (sceFontGetNumFontList answers 1), so these answer
    // in the same terms: the alternative character is accepted, the list
    // entry the game asks for is left as the game initialised it, and the
    // font the game looks for is index 0 with no error.
    hle.add("sceLibFont", "sceFontSetAltCharacterCode", [](Runtime &, AllegrexContext &ctx) {
        kernel().finish(ctx, 0u);
    });
    hle.add("sceLibFont", "sceFontGetFontList", [](Runtime &, AllegrexContext &ctx) { kernel().finish(ctx, 0u); });
    hle.add("sceLibFont", "sceFontFindFont", [](Runtime &rt, AllegrexContext &ctx) {
        if (arg(ctx, 2) != 0u) rt.memory().store32(arg(ctx, 2), 0u);
        kernel().finish(ctx, 0u);
    });

    wrap_vblank_waits(hle);

    // What DLC the game will find, in the log (d012_dlc.cpp).
    dlc::install(hle);
    // Bartz's looks from DLC given his original moves as the game reads them
    // (d012_original_moves_feature.cpp): before the packs, whose files it
    // must see.
    original_moves::install_looks();
    // DLC packs, a folder each in <data dir>/dlc (d012_dlc_packs.cpp).
    dlc_packs::install(hle);
    // Online play: the log unbuffered and the clock reads traced in network
    // battles (d012_comm_battle.cpp), and the library maths' fingerprint.
    comm_battle::install(hle);
    // Save states and their test (d012_rollback.cpp).
    input::add_to_snapshots();
    sync::add_to_snapshots();
    rollback::install();
    math_check::run_if_asked();
    // The frame's input record (d012_input.cpp): the innermost pad-read
    // wrapper, so it goes before every other.
    input::install(hle);
    // Japanese voices from the player's Japanese disc (d012_voices.cpp).
    voices::install(hle);
    voices::install_menu(hle);
    // Mods: music added to the game (d012_mods.cpp, docs/port/mod-folder.md).
    mods::install(hle);
    model_memory::trace_heaps();
    // The loading screen's music choice by series (d012_bgm_playlist.cpp).
    playlist::install(hle);
    // The 10 Skills cheat's page hint (d012_skill_pages.cpp).
    skill_pages::install();
    // The right-stick battle camera and R3 (d012_camera.cpp).
    camera::install(hle);
    // Bloom and the Video page's switch for it (d012_bloom.cpp).
    bloom::install(hle);
    // Local versus: player 2 on a second controller (d012_versus.cpp), after
    // the camera's wrapper so the menus' pad swap is the last word.
    versus::install(hle);
    // Online play, phase 0: a pinned PSP clock (d012_sync.cpp).
    sync::install(hle);
    // Test switches, off by default (d012_test_switches.cpp).
    test_switches::install(hle);
    // Checking for a newer version (d012_updates.cpp).
    updates::install(hle);
    // A modded disc on and off, on the System page (d012_disc_mod.cpp).
    disc_mod::install(hle);
    // Mods and DLC through Android's file picker (d012_android_import.cpp).
    android_import::install(hle);
    // The Discord status (d012_discord.cpp).
    discord::install(hle);
    // Jecht timing (d012_jecht_timing.cpp): reads the pad the game read, so after the other wrappers.
    jecht_timing::install(hle);
    dialogs::install(hle);
    // A refused replay's message, over the save utility's status
    // (d012_replay.cpp; not with D012_REPLAY_TRACK=0).
    replay::install(hle);
    // A mod's abilities kept out of the save file (d012_mod_abilities.cpp):
    // after the dialogs, so it wraps their save utility polls.
    mod_abilities::install_saves(hle);
}

void patch_loaded_image(psprecomp::Runtime &runtime, const psprecomp::Elf32Image &elf) {
    (void)runtime;
    (void)elf;
}

} // namespace d012
