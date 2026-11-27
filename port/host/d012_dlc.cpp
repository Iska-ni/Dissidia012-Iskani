// Downloadable content: what the game will find, said once at start.
//
// The game reads DLC from ms0:/PSP/GAME/<disc id>/<name hash>.edat (main
// 0x088626AC; docs/research/character-assets.md section 7) and nothing else,
// the disc id being the one its data names: ULUS10566, or ULES01505 on the
// European disc (docs/port/regions.md):
// music packs, costumes and the Aerith key, each file looked up by the hash of
// its name when the game wants it. The port only reports here, so that a
// player who added DLC can see in the log whether it is where the game looks:
//
//   [dlc] 222 files in <ms0>/PSP/GAME/ULUS10566
//   [dlc] none in <ms0>/PSP/GAME/ULUS10566
//
// and, for .edat files in another folder of PSP/GAME (a copy named after the
// other release is the usual one), that the game never reads them there. Files still in PSP's EDATA form (they start "\0PSPEDAT") are
// counted apart: PortableKit's sceNpDrmEdataSetupKey does not decrypt, and
// the port has been tried with decrypted DLC only (31 October 2026: the USA
// DLC's 13 music packs and 43 costumes, docs/port/bgm-playlist-design.md).
//
// The memory stick is <prefix>_MEMORY_STICK_DIR when set (run_d012.py,
// play_d012.ps1 and the packaged and installer builds set it,
// d012_portable.cpp), else <data dir>/ms0 as PortableKit's main uses.
//
// Aerith with a disc mod. Aerith the assist is the game's one DLC character:
// main 0x0885C01C(key, heap), from the menu (0x089DEAA8), reads dlc/aerith.txt
// and the key file dlc/aerith.bin (2f9c99ab.edat on the memory stick) and,
// when they match, sets the byte at `key` to 1; main 0x0885C304(key) only
// returns that byte. Its callers (main 0x088AB800, 0x088ABBF4, 0x088D5AC8,
// 0x088F6A58, 0x088F9BB0, 0x0892905C, menu 0x089DFD6C) leave her out without
// it, and the battle setup (0x088F9BB0) takes her off a fighter's assist
// (docs/research/roster-and-save.md). A disc mod plays on a memory stick of
// its own (ms0-patched, docs/port/disc-mods.md), which has no DLC unless the
// player copies it there. Emendatus makes Aerith a fighter, lists her as an
// assist without the key, and leaves this check as it is, so a fighter given
// her as assist went into battle without one. While a disc mod plays,
// 0x0885C304 answers 1, as the game does with her key; with the release disc
// the game's own byte. D012_NO_MOD_AERITH=1 keeps the game's answer with a mod
// too. Every caller is in another generated unit, so they all see the
// replacement.
//
// MIT licence; see port/README.md.

#include "d012_dlc.hpp"

#include "d012_decomp_harness.hpp"

#include "hle/hle_common.hpp"
#include "install/user_data.hpp"
#include "patched_edition.hpp"
#include "profile.hpp"

#include <array>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace d012::dlc {
namespace {

std::string utf8(const std::filesystem::path &path) { return portablekit::install::path_to_utf8(path); }

std::string lower(std::string text) {
    for (char &c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

std::filesystem::path memory_stick() {
    // The folder PortableKit serves as ms0: (a disc mod's own while one plays,
    // ms0-patched); before its file system is set up, where it will be.
    if (const std::filesystem::path &ms0 = portablekit::memory_stick_path(); !ms0.empty()) return ms0;
    if (const char *dir = portablekit::env("MEMORY_STICK_DIR"); dir != nullptr && *dir != '\0')
        return portablekit::install::path_from_utf8(dir);
    try {
        return portablekit::install::user_data_directory() / "ms0";
    } catch (const std::exception &) {
        return {};
    }
}

struct Count {
    int files = 0;
    int encrypted = 0;  // still PSP EDATA ("\0PSPEDAT")
};

Count count_edat(const std::filesystem::path &folder) {
    Count count;
    std::error_code ec;
    for (const auto &entry : std::filesystem::directory_iterator(folder, ec)) {
        if (!entry.is_regular_file(ec) || lower(utf8(entry.path().extension())) != ".edat") continue;
        ++count.files;
        std::array<char, 8> head{};
        std::ifstream in(entry.path(), std::ios::binary);
        if (in.read(head.data(), head.size()) && std::string(head.data(), head.size()) == std::string("\0PSPEDAT", 8))
            ++count.encrypted;
    }
    return count;
}

void report() {
    const std::filesystem::path ms0 = memory_stick();
    if (ms0.empty()) return;
    const std::filesystem::path games = ms0 / "PSP" / "GAME";
    const std::string disc_id = portablekit::active_disc_id();
    const std::filesystem::path ours = games / disc_id;
    std::error_code ec;
    const Count found = std::filesystem::is_directory(ours, ec) ? count_edat(ours) : Count{};
    if (found.files == 0) std::cout << "[dlc] none in " << utf8(ours) << "\n";
    else std::cout << "[dlc] " << found.files << " files in " << utf8(ours) << "\n";
    if (found.encrypted != 0)
        std::cout << "[dlc] " << found.encrypted << (found.encrypted == 1 ? " of them is" : " of them are")
                  << " still encrypted, as a PSP keeps them; the port has "
                  << "been tried with decrypted DLC only and may not read these\n";
    for (const auto &entry : std::filesystem::directory_iterator(games, ec)) {
        if (!entry.is_directory(ec) || entry.path().filename() == disc_id) continue;
        const Count other = count_edat(entry.path());
        if (other.files == 0) continue;
        std::cout << "[dlc] warning: " << other.files << " DLC files in " << utf8(entry.path())
                  << " are never read: the game reads DLC only from a folder named " << disc_id
                  << " (rename the folder to use them)\n";
    }
}

// --- Aerith with a disc mod (see the top of the file) ---

namespace decomp = d012::decomp;

constexpr std::uint32_t kAerithUnlocked = 0x0885C304u;  // (key) -> the u8 at key

bool mod_aerith_wanted() {
    const char *text = std::getenv("D012_NO_MOD_AERITH");
    return text == nullptr || std::strcmp(text, "1") != 0;
}

// The game's own answer: the byte its key check set.
void aerith_unlocked_game(Guest *g, const decomp::CallState &in, GuestRegs &out) { out.v0 = g_ld8(g, in.gpr[4]); }

void aerith_unlocked(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    aerith_unlocked_game(g, in, out);
    if (out.v0 != 0u || !portablekit::patched::active() || !mod_aerith_wanted()) return;
    out.v0 = 1u;
    static bool told = false;
    if (!told) {
        told = true;
        std::cout << "[dlc] Aerith's key is not on this memory stick; she is unlocked anyway, since a disc mod "
                     "is playing (D012_NO_MOD_AERITH=1 to leave her locked)"
                  << std::endl;
    }
}

struct Install {
    Install() {
        static const decomp::Override overrides[] = {
            {kAerithUnlocked, "aerith_unlocked", decomp::Module::Main, decomp::Returns::Integer, &aerith_unlocked,
             true, nullptr, &aerith_unlocked_game},
        };
        decomp::add_overrides(overrides, sizeof overrides / sizeof overrides[0], true);
    }
} install_overrides;

} // namespace

std::filesystem::path folder() {
    const std::filesystem::path ms0 = memory_stick();
    if (ms0.empty()) return {};
    return ms0 / "PSP" / "GAME" / portablekit::active_disc_id();
}

void install(portablekit::HleRegistrar &) {
    static bool installed = false;
    if (installed) return;
    installed = true;
    report();
}

} // namespace d012::dlc
