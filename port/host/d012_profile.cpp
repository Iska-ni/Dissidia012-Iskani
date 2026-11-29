// The PortableKit profile for Dissidia 012 Duodecim Final Fantasy, USA
// release ULUS10566 v1.00, and the European release ULES01505 v1.00, whose
// disc holds the same executable (docs/port/regions.md).
//
// Constants only, as PortableKit's profile guide asks. Every value here is a
// fact about the game's own files (hashes, header words, addresses from the
// executable's program headers) or a choice of this port's names. Nothing in
// this file is derived from the game's code.
//
// MIT licence; see port/README.md.

#include "profile.hpp"

#include "gpu/frame_interpolation.hpp"

#include "d012_bloom.hpp"
#include "d012_button_prompts.hpp"
#include "d012_cheats.hpp"
#include "d012_disc_mod.hpp"
#include "d012_hle.hpp"
#include "d012_no_window.hpp"
#include "d012_online.hpp"
#include "d012_replay.hpp"
#include "d012_source_hash.hpp"
#include "d012_version.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <iterator>
#include <string>
#include <string_view>

#if defined(PORTABLEKIT_ANDROID_APP) && defined(D012_INSTALLER_BUILD)
#include <filesystem>
namespace portablekit::install {
class InstallerUi;
}
namespace d012::device_compile {
// d012_device_compile.cpp
bool prepare(portablekit::install::InstallerUi *ui, const std::filesystem::path &executable,
             const std::filesystem::path &disc_image);
}
#elif defined(__linux__) && defined(D012_INSTALLER_BUILD)
#include "d012_update_install.hpp"
#include <filesystem>
namespace portablekit::install {
class InstallerUi;
}
namespace d012::game_code {
// d012_game_code.cpp
bool prepare_at_start(portablekit::install::InstallerUi *ui, const std::filesystem::path &executable,
                      const std::filesystem::path &disc_image);
}
#elif defined(_WIN32) && defined(D012_INSTALLER_BUILD)
#include <filesystem>
namespace portablekit::install {
class InstallerUi;
}
namespace d012::game_code {
// d012_game_code.cpp
bool prepare_at_start(portablekit::install::InstallerUi *ui, const std::filesystem::path &executable,
                      const std::filesystem::path &disc_image);
}
#endif

#if defined(D012_INSTALLER_BUILD)
#include "d012_mod_code.hpp"

namespace {

// Each system's own step before the game starts (the game's code made or
// checked), then a disc mod's learned code compiled (d012_mod_code.cpp).
bool prepare_game(portablekit::install::InstallerUi *ui, const std::filesystem::path &executable,
                  const std::filesystem::path &disc_image) {
#if defined(PORTABLEKIT_ANDROID_APP)
    if (!d012::device_compile::prepare(ui, executable, disc_image)) return false;
#elif defined(__linux__)
    if (!d012::update_install::prepare_after_update(ui, executable, disc_image)) return false;
    if (!d012::game_code::prepare_at_start(ui, executable, disc_image)) return false;
#elif defined(_WIN32)
    if (!d012::game_code::prepare_at_start(ui, executable, disc_image)) return false;
#endif
    d012::mod_code::prepare(ui);
    return true;
}

} // namespace
#endif

#include <cstddef>

// The menu's faces, compiled in by port/CMakeLists.txt from fonts/.
namespace d012 {
extern const unsigned char kHeadingFont[];
extern const std::size_t kHeadingFontSize;
extern const unsigned char kBodyFont[];
extern const std::size_t kBodyFontSize;
extern const unsigned char kCapsFont[];
extern const std::size_t kCapsFontSize;
// And its pictures of the game (menu/*.png).
extern const unsigned char kBloomOffPicture[];
extern const std::size_t kBloomOffPictureSize;
extern const unsigned char kBloomOnPicture[];
extern const std::size_t kBloomOnPictureSize;
} // namespace d012

namespace portablekit {
namespace {

// The game's ad hoc groups as the Network page names them
// (docs/port/communication-mode.md, sections 1 to 3): the Online Lobby's
// lobby n joins "LOBBY<n - 1>" and the list names it; Group Battle's rooms are
// listed in "MLOBBY"; a 1-on-1 battle and a filled Group Battle room are the
// host's 8 random digits; Communications exchanges data in "DISCOVER".
constexpr const char *kLobbyNames[] = {
    "Cornelia", "Fynn",    "Palamecia", "Sasune", "Baron",      "Tycoon",    "Bal",    "Figaro",
    "Midgar",   "Balamb",  "Galbadia",  "Esthar", "Alexandria", "Lindblum",  "Besaid", "Zanarkand",
};

// The tag this copy gives the ad hoc server (GameProfile::adhoc_version): what
// a battle's start needs both players to share (d012_comm_battle.cpp), the
// port's source and the compiler's kind, so that a public server shows each
// player only the players they can battle (docs/port/online-matchmaking.md,
// section 8).
std::string adhoc_version() {
    std::string tag = std::string(d012::source_hash()).substr(0, 16u);
#if defined(_MSC_VER)
    tag += "-msvc" + std::to_string(_MSC_FULL_VER);
#else
    tag += "-std";
#endif
    return tag;
}

std::string adhoc_group_name(std::string_view group) {
    const auto digits = [](std::string_view text) {
        return !text.empty() && text.size() <= 8u &&
               std::all_of(text.begin(), text.end(), [](char c) { return c >= '0' && c <= '9'; });
    };
    if (group.size() > 5u && group.substr(0, 5u) == "LOBBY" && digits(group.substr(5u))) {
        const int number = std::stoi(std::string(group.substr(5u))) + 1;
        std::string name = "Lobby " + std::to_string(number);
        if (number <= static_cast<int>(std::size(kLobbyNames))) name += std::string(" ") + kLobbyNames[number - 1];
        return name;
    }
    if (group == "MLOBBY") return "Group Battle rooms";
    if (group.size() == 8u && digits(group)) return "A battle or party room";
    if (group == "DISCOVER") return "Communications";
    return {};
}

// The game names its saves "ms0:/PSP/SAVEDATA/%s%s": the disc id followed by
// the slot. Slots 00 and 01 were seen in the emulator; whether the game uses
// more than two is not checked yet.
constexpr SaveFolder kSaveFolders[] = {
    {"ULUS10566GameData00", "Save slot 1", true},
    {"ULUS10566GameData01", "Save slot 2", true},
};

// The European disc: the same executable, overlays and data files, byte for
// byte, but for its encrypted EBOOT.BIN and the header of PACKAGE.BIN. The
// game takes its disc id from that header, so on this disc it saves as
// ULES01505 and reads DLC from PSP/GAME/ULES01505.
constexpr SaveFolder kEuropeanSaveFolders[] = {
    {"ULES01505GameData00", "Save slot 1", true},
    {"ULES01505GameData01", "Save slot 2", true},
};

constexpr RegionRelease kRegionReleases[] = {
    {.disc_id = "ULES01505",
     .disc_id_display = "ULES-01505",
     .release_name = "the European release",
     // sha256 of PSP_GAME/SYSDIR/EBOOT.BIN on the European disc; it
     // decrypts to executable_sha256 below.
     .encrypted_executable_sha256 = "0c0c12c0f46e9cc37adb0a649a761975fab92a20c8d2e9252f514ef29d1ca289",
     .save_game_name = "ULES01505",
     .save_folders = kEuropeanSaveFolders},
};

// Releases a player may have instead. The Japanese one is built from other
// code (docs/port/regions.md); the Asian one, sold under two serials, was
// not looked at.
constexpr OtherRelease kOtherReleases[] = {
    {"NPJH50377", "This is the Japanese release, a different build of the game; only the North American and "
                  "European releases work."},
    {"UCAS40329", "This is the Asian release, which has not been checked; only the North American and European "
                  "releases work."},
    {"UCKS45166", "This is the Asian release, which has not been checked; only the North American and European "
                  "releases work."},
};

// One overlay window. The game loads OVL_MENU_APP.ELF, OVL_BATTLE_APP.ELF or
// OVL_EXTRA_APP.ELF there; each is one PT_LOAD segment at 0x089DD4C0. The
// end is the end of the largest (battle, 1,596,080 bytes) rounded up to the
// next section of main.
constexpr std::uint32_t kOverlaySlots[] = {0x089DD4C0u, 0x08B62F70u};

// Frame interpolation's distances, in the game's world units. Battle's world
// is in metres or close to it: the near fighter is drawn about 6.4 units from
// the eye, the far one 12.7, the arena's edges about 40 (a display list of a
// Quick Battle, frame 15150 of the route in docs/port/bring-up-log.md). The
// framework's defaults were measured on a world about a hundred times finer.
// Measured in battle (<prefix>_TRACE_INTERPOLATION=frames): the camera moves
// up to 2.7 units a game frame while it follows a dash; effect draws paired
// with the wrong instance of their mesh jump 20 to 40 units with the camera
// standing still. The angles and the matched fraction are the defaults.
constexpr gpu::interpolation::CutThresholds kInterpolationThresholds{
    .max_camera_distance = 4.0f,
    .continuous_distance_margin = 0.6f,
    .max_continuous_distance = 8.0f,
    .max_own_motion = 4.0f,
};

// Pixel art drawn sharp whatever the Texture filter setting says. The chocobo
// on the white loading screen between battles and menus, with its note,
// carrot, chest and Zzz bubbles: a 64x128 texture whose key is as Dump
// textures names it. Smoothed at a higher resolution, it blurred.
constexpr SharpTexture kSharpTextures[] = {
    {"0000000042af9f8c2c87379b", 64u, 128u},
};


// Battle moves made from two buttons together, one key each (Controls >
// Keyboard and mouse): the dodge, dash, EX Mode, summon and the two assists.
constexpr std::uint32_t kL = 0x0100u, kR = 0x0200u, kTriangle = 0x1000u, kCircle = 0x2000u, kCross = 0x4000u,
                        kSquare = 0x8000u;
constexpr ComboControl kCombos[] = {
    {"dodge", "Dodge (R + ×)", kR | kCross, input::key(6)},                  // C
    {"dash", "Dash (R + △)", kR | kTriangle, input::key(21)},                // R
    {"ex_mode", "EX Mode (R + □)", kR | kSquare, input::key(10)},            // G
    {"summon", "Summon (R + ○)", kR | kCircle, input::key(25)},              // V
    {"brave_assist", "Brave assist (L + ○)", kL | kCircle, input::key(29)},  // Z
    {"hp_assist", "HP assist (L + □)", kL | kSquare, input::key(27)},        // X
};

// The mouse wheel moves through the game's lists, as D-pad up and down.
void keyboard_defaults(input::Bindings &bindings, bool &) {
    bindings[static_cast<std::size_t>(input::Action::Up)][1] = input::kWheelUp;
    bindings[static_cast<std::size_t>(input::Action::Down)][1] = input::kWheelDown;
}

// Bloom's two pictures beside its row: the world map at ×4, the same moment
// off and on (menu/bloom-*.png).
std::span<const SettingPictures> setting_pictures() {
    static const SettingPictures pictures[] = {{
        .key = "game.bloom",
        .off = {d012::kBloomOffPicture, d012::kBloomOffPictureSize},
        .on = {d012::kBloomOnPicture, d012::kBloomOnPictureSize},
        .note = "The world map at Resolution ×4, the same moment with Bloom off and on.",
        .is_on = &d012::bloom::enabled,
    }};
    return pictures;
}

// The menu's looks (docs/port/menu.md), chosen on the System page (Menu
// theme): Cinzel for titles and Barlow for text in every one
// (port/CMakeLists.txt embeds them), and the colours below. The first is the
// default.
struct MenuColours {
    const char *key;   // settings.ini: ui.menu_theme
    const char *name;  // in the menu
    std::uint32_t backdrop, panel, edge, row_hover, focus, focus_end, accent, highlight, heading, section, text,
        text_dim, text_faint, text_disabled, value, danger, good, track;
};

constexpr MenuColours kMenuColours[] = {
    // The Dissidia 012 logo: its letters' champagne pewter on the sepia ink round
    // them, Chaos's slate for section names and the bar's far end, 012 in
    // champagne.
    {"d012", "Dissidia 012", 0x0D0B08EEu, 0x18150FF2u, 0xE8E2D438u, 0xE1D8BC1Au, 0x6D6957D9u, 0x505F6F50u, 0x8A8569FFu,
     0xD4C8A7FFu, 0xF2F0EAFFu, 0xA0AFC0FFu, 0xE6E3DBFFu, 0xB3AEA2FFu, 0x868174FFu, 0x5B574DFFu, 0xD5D0C4FFu,
     0xE4705EFFu, 0xA9C98AFFu, 0xE8E2D429u},
    // The same as the logo is printed, on white: ink text, a pewter bar, slate
    // switches, 012 in pewter bronze.
    {"d012-white", "Dissidia 012 (white)", 0xF2F0EBE8u, 0xFAF9F5F5u, 0x1F160C2Eu, 0x1F160C10u, 0xC4BFA7E6u,
     0xA9B4C260u, 0x60758BFFu, 0x847858FFu, 0x1A140CFFu, 0x6B7E91FFu, 0x241E16FFu, 0x4F493FFFu, 0x7A7468FFu,
     0xA8A397FFu, 0x2F2920FFu, 0xB8392BFFu, 0x3D7A3AFFu, 0x1F160C33u},
    // Dissidia's two gods. Chaos: obsidian and crimson, gold 012.
    {"chaos", "Chaos", 0x0E0708EEu, 0x1C0E11F2u, 0xF0DCDC38u, 0xFF9A9A1Au, 0xA82236D9u, 0x8A1A2C14u, 0xE0485AFFu,
     0xE2B65CFFu, 0xF7EFEAFFu, 0xE0948BFFu, 0xEDE3E0FFu, 0xC2ABA8FFu, 0x94807EFFu, 0x66585AFFu, 0xDCCDCAFFu,
     0xF59A5CFFu, 0x8FD19EFFu, 0xF0DCDC29u},
    // Cosmos: graphite and silver, crimson 012.
    {"cosmos", "Cosmos", 0x0A0B0DEEu, 0x15171BF2u, 0xE6E8EC38u, 0xE6E8EC1Au, 0x737884D9u, 0x5E636E14u, 0x8C929EFFu,
     0xD4404FFFu, 0xF7F8FAFFu, 0xB4BAC6FFu, 0xE6E8ECFFu, 0xAEB3BDFFu, 0x838894FFu, 0x5C606AFFu, 0xD2D6DDFFu,
     0xE46A6AFFu, 0x8FD19EFFu, 0xE6E8EC29u},
    // Cosmos on white: pearl and silver, dark text, crimson 012 and switches.
    {"cosmos-white", "Cosmos (white)", 0xEEF0F3E8u, 0xF8F9FBF5u, 0x1A1D242Eu, 0x1A1D2410u, 0xBCC2CCE6u, 0xBCC2CC1Au,
     0xC8454FFFu, 0xC42F3EFFu, 0x15171CFFu, 0x7C828EFFu, 0x23262DFFu, 0x4E535EFFu, 0x767B86FFu, 0xA3A8B2FFu,
     0x30343CFFu, 0xC0392BFFu, 0x2E8B57FFu, 0x1A1D2433u},
    // Final Fantasy I to XIII, each from its logo: the main colour for the bar,
    // the accent and the base's tint, and a second colour from it for 012 and
    // the tab line.
    // I, the Warrior of Light: steel and ice blue.
    {"ff1", "Final Fantasy I", 0x090E10EEu, 0x13191EF2u, 0xE4ECF138u, 0x8CCAF21Au, 0x396C8DD9u, 0x2F597314u,
     0x3A88BAFFu, 0xA9D4F5FFu, 0xF3F7F9FFu, 0x88B3CFFFu, 0xE5EAEEFFu, 0xB2BFC7FFu, 0x8697A2FFu, 0x5A6972FFu,
     0xCED8DEFFu, 0xE46A78FFu, 0x8FD19EFFu, 0xE4ECF129u},
    // II, the Emperor: rose and magenta.
    {"ff2", "Final Fantasy II", 0x11090DEEu, 0x1F1219F2u, 0xF1E4EB38u, 0xF28CC21Au, 0xBF2274D9u, 0x9D1C5F14u,
     0xE93693FFu, 0xF2A7C3FFu, 0xF9F3F6FFu, 0xEC91C1FFu, 0xEEE5EAFFu, 0xC7B2BDFFu, 0xA28695FFu, 0x725A67FFu,
     0xDECED7FFu, 0xE46A78FFu, 0x8FD19EFFu, 0xF1E4EB29u},
    // III, the Onion Knight: cyan and teal.
    {"ff3", "Final Fantasy III", 0x091011EEu, 0x121D1FF2u, 0xE4EFF138u, 0x8CE3F21Au, 0x127181D9u, 0x0F5D6A14u,
     0x0D8EA4FFu, 0x7FE3C8FFu, 0xF3F8F9FFu, 0x26BED8FFu, 0xE5EDEEFFu, 0xB2C4C7FFu, 0x869EA2FFu, 0x5A6F72FFu,
     0xCEDCDEFFu, 0xE46A78FFu, 0x8FD19EFFu, 0xE4EFF129u},
    // IV, Golbez: indigo violet, a red flare.
    {"ff4", "Final Fantasy IV", 0x0A0910EEu, 0x14121EF2u, 0xE7E4F138u, 0xA08CF21Au, 0x6A56BFD9u, 0x57479D14u,
     0x8572D6FFu, 0xE0483EFFu, 0xF4F3F9FFu, 0xB1A6DDFFu, 0xE6E5EEFFu, 0xB6B2C7FFu, 0x8B86A2FFu, 0x5E5A72FFu,
     0xD1CEDEFFu, 0xE46A78FFu, 0x8FD19EFFu, 0xE7E4F129u},
    // V, the wind drake: orchid lilac.
    {"ff5", "Final Fantasy V", 0x100910EEu, 0x1D121EF2u, 0xEFE4F138u, 0xE68CF21Au, 0x9C40A8D9u, 0x80348A14u,
     0xBF55CEFFu, 0xF0B8E8FFu, 0xF8F3F9FFu, 0xD29BD9FFu, 0xEDE5EEFFu, 0xC5B2C7FFu, 0x9F86A2FFu, 0x6F5A72FFu,
     0xDCCEDEFFu, 0xE46A78FFu, 0x8FD19EFFu, 0xEFE4F129u},
    // VI, Terra and her Magitek armour: blood red on black.
    {"ff6", "Final Fantasy VI", 0x110909EEu, 0x1F1212F2u, 0xF1E4E538u, 0xF28C931Au, 0xC91D29D9u, 0xA5182114u,
     0xEF3B48FFu, 0xFF5A50FFu, 0xF9F3F3FFu, 0xEC969CFFu, 0xEEE5E5FFu, 0xC7B2B4FFu, 0xA28688FFu, 0x725A5BFFu,
     0xDECECFFFu, 0xF59A5CFFu, 0x8FD19EFFu, 0xF1E4E529u},
    // VII, Meteor: deep green, a pale blue glow.
    {"ff7", "Final Fantasy VII", 0x09110DEEu, 0x121F19F2u, 0xE4F1EB38u, 0x8CF2C61Au, 0x11764AD9u, 0x0E613D14u,
     0x0C9459FFu, 0xA8CCF2FFu, 0xF3F9F6FFu, 0x23C57FFFu, 0xE5EEEAFFu, 0xB2C7BEFFu, 0x86A296FFu, 0x5A7268FFu,
     0xCEDED7FFu, 0xE46A78FFu, 0xB5E07AFFu, 0xE4F1EB29u},
    // VIII, Squall and Rinoa: red into orange, yellow.
    {"ff8", "Final Fantasy VIII", 0x110A09EEu, 0x1F1312F2u, 0xF1E6E438u, 0xF2988C1Au, 0xC22E1CD9u, 0x96451550u,
     0xEE402AFFu, 0xF8DC2AFFu, 0xF9F4F3FFu, 0xEB988DFFu, 0xEEE6E5FFu, 0xC7B4B2FFu, 0xA28986FFu, 0x725D5AFFu,
     0xDED0CEFFu, 0xF59A5CFFu, 0x8FD19EFFu, 0xF1E6E429u},
    // IX, the crystal: bronze and pale gold.
    {"ff9", "Final Fantasy IX", 0x110E09EEu, 0x1F1A12F2u, 0xF1ECE438u, 0xF2CD8C1Au, 0x81622BD9u, 0x6A502314u,
     0xA6792AFFu, 0xF6E4A0FFu, 0xF9F7F3FFu, 0xCDA868FFu, 0xEEEBE5FFu, 0xC7C0B2FFu, 0xA29886FFu, 0x72695AFFu,
     0xDED8CEFFu, 0xE46A78FFu, 0x8FD19EFFu, 0xF1ECE429u},
    // X, Yuna and Sin: blue into violet, gold.
    {"ff10", "Final Fantasy X", 0x090C11EEu, 0x12171FF2u, 0xE4E9F138u, 0x8CB5F21Au, 0x2E65BAD9u, 0x7933CC70u,
     0x4380DEFFu, 0xEED131FFu, 0xF3F5F9FFu, 0x8EAFE3FFu, 0xE5E8EEFFu, 0xB2BAC7FFu, 0x8691A2FFu, 0x5A6372FFu,
     0xCED4DEFFu, 0xE46A78FFu, 0x8FD19EFFu, 0xE4E9F129u},
    // XI, the adventurers: steel teal and seafoam.
    {"ff11", "Final Fantasy XI", 0x090F10EEu, 0x121C1EF2u, 0xE4EFF138u, 0x8CE0F21Au, 0x2F6F7DD9u, 0x275B6614u,
     0x2F8CA0FFu, 0xB3E2DDFFu, 0xF3F8F9FFu, 0x6FB8C8FFu, 0xE5ECEEFFu, 0xB2C4C7FFu, 0x869DA2FFu, 0x5A6E72FFu,
     0xCEDBDEFFu, 0xE46A78FFu, 0x8FD19EFFu, 0xE4EFF129u},
    // XII, the Judge at dusk: coral over slate, peach.
    {"ff12", "Final Fantasy XII", 0x090C11EEu, 0x12171FF2u, 0xE4EAF138u, 0xF2A58C1Au, 0xAE4625D9u, 0x8E3A1E14u,
     0xE05225FFu, 0xFAC49EFFu, 0xF3F6F9FFu, 0xE59C84FFu, 0xE5E9EEFFu, 0xB2BBC7FFu, 0x8692A2FFu, 0x5A6472FFu,
     0xCED5DEFFu, 0xF07A9AFFu, 0x8FD19EFFu, 0xE4EAF129u},
    // XIII, Lightning: aqua mint, rose.
    {"ff13", "Final Fantasy XIII", 0x091110EEu, 0x121F1EF2u, 0xE4F1F038u, 0x8CF2EC1Au, 0x1D726DD9u, 0x175E5914u,
     0x199088FFu, 0xF0A6C8FFu, 0xF3F9F9FFu, 0x30C1B7FFu, 0xE5EEEDFFu, 0xB2C7C6FFu, 0x86A2A0FFu, 0x5A7271FFu,
     0xCEDEDDFFu, 0xE46A78FFu, 0xB5E07AFFu, 0xE4F1F029u},
};

constexpr std::size_t kMenuThemeCount = std::size(kMenuColours);

const std::array<InterfaceTheme, kMenuThemeCount> &menu_themes() {
    static const auto themes = [] {
        std::array<InterfaceTheme, kMenuThemeCount> out{};
        for (std::size_t i = 0; i < kMenuThemeCount; ++i) {
            const MenuColours &c = kMenuColours[i];
            out[i] = InterfaceTheme{
                .backdrop = c.backdrop,
                .panel = c.panel,
                .edge = c.edge,
                .row_hover = c.row_hover,
                .focus = c.focus,
                .focus_end = c.focus_end,
                .accent = c.accent,
                .highlight = c.highlight,
                .heading = c.heading,
                .section = c.section,
                .text = c.text,
                .text_dim = c.text_dim,
                .text_faint = c.text_faint,
                .text_disabled = c.text_disabled,
                .value = c.value,
                .danger = c.danger,
                .good = c.good,
                .track = c.track,
                .heading_font = {d012::kHeadingFont, d012::kHeadingFontSize},
                .body_font = {d012::kBodyFont, d012::kBodyFontSize},
                .caps_font = {d012::kCapsFont, d012::kCapsFontSize},
                .title = "Dissidia",
                .title_accent = "012",
                .subtitle = "Duodecim Final Fantasy",
            };
        }
        return out;
    }();
    return themes;
}

const std::array<ThemeChoice, kMenuThemeCount> &menu_theme_choices() {
    static const auto choices = [] {
        std::array<ThemeChoice, kMenuThemeCount> out{};
        for (std::size_t i = 0; i < kMenuThemeCount; ++i)
            out[i] = ThemeChoice{kMenuColours[i].key, kMenuColours[i].name, &menu_themes()[i]};
        return out;
    }();
    return choices;
}

} // namespace

const GameProfile &game() {
    static const GameProfile profile{
        .app_name = "D012Native",
        .project_name = "Dissidia 012 Native",
        .project_version = d012::kVersion,
        .env_prefix = "D012",
        .data_organization = "Decomp-Dissidia",
        .data_application = "D012Native",

        .disc_id = "ULUS10566",
        .disc_id_display = "ULUS-10566",
        .game_title = "Dissidia 012 Duodecim Final Fantasy",
        .executable_path_on_disc = "PSP_GAME/SYSDIR/EBOOT.BIN",
        .param_sfo_path_on_disc = "PSP_GAME/PARAM.SFO",
        .release_name = "the North American release",
        .region_releases = kRegionReleases,
        .other_releases = kOtherReleases,
        // sha256 of PSP_GAME/SYSDIR/EBOOT.BIN on the disc, and of its
        // decryption (build/ULUS10566/EBOOT.ELF, tools/decrypt_main.sh).
        .encrypted_executable_sha256 = "8fbf3541ab121aff85aae72795760736dfe37706996b2b0f9b81d36fc98f3394",
        .executable_sha256 = "0bc8e779aad2814a3d1bd77346f69ca5e16665845ed053cd0ad44a9cbfaefe6d",
        // The word at 0xD0 of EBOOT.BIN and the key that tag selects, the
        // same public value pspdecrypt and the PSP emulators carry; with it
        // --install image.iso decrypts the disc's EBOOT.BIN itself, so a
        // player needs only their own disc image (owner's decision,
        // 24 October 2026).
        .decryption_tag = 0xD91613F0u,
        .decryption_key = {0xEB, 0xFF, 0x40, 0xD8, 0xB4, 0x1A, 0xE1, 0x66,
                           0x91, 0x3B, 0x8F, 0x64, 0xB6, 0xFC, 0xB7, 0x12},

        .load_base = 0x08804000u,
        // A PSP-2000's 64 MiB. The game's own blocks stay in the first 32
        // MiB, a PSP-1000's: the rest is kept from the kernel for the port
        // (d012_model_memory.hpp).
        .guest_ram_bytes = 64u * 1024u * 1024u,
        .boot_path = "disc0:/PSP_GAME/SYSDIR/EBOOT.BIN",
        .overlay_slots = kOverlaySlots,

        .save_game_name = "ULUS10566",
        .save_folders = kSaveFolders,
        // A replay whose battle needs the port's input is saved as
        // PCREPLAY.BIN, and loads and plays with it (d012_replay.cpp; not
        // with D012_REPLAY_TRACK=0).
        .save_files = {d012::replay::before_save, d012::replay::file_to_load, d012::replay::after_load},

        // Both releases announce the North American code, so a European copy
        // and a North American one can find each other.
        .adhoc_product_code = "ULUS10566",
        .adhoc_group_name = adhoc_group_name,
        .adhoc_version = adhoc_version,
        // Play online (d012_online.hpp, docs/port/online-matchmaking.md).
        .public_server = d012::online::public_server,
        .public_server_players = d012::online::players,
        // Asked from the Communications Mode menu instead, where Back returns
        // to the menu (d012_online_menu.cpp).
        .adhoc_choice_at_init = false,

        // The keyboard: the mouse wheel on the D-pad, and a key each for the
        // battle moves made from two buttons together.
        .keyboard_defaults = &keyboard_defaults,
        .combos = kCombos,

        // L2 and R2, which a PSP lacks, switch the loading screen's D-pad
        // between its menu and the battle music (d012_bgm_playlist.cpp); R3
        // recentres the battle camera (d012_camera.cpp).
        .extra_buttons = input::kExtraL2 | input::kExtraR2 | input::kExtraR3,

        .register_extra_hle = &d012::register_extra_hle,
        .patch_loaded_image = &d012::patch_loaded_image,
        // No window (no working Vulkan driver, issue 24): the setup's build
        // says why and ends (d012_no_window.cpp).
        .renderer_unavailable = &d012::renderer_unavailable,
#if defined(PORTABLEKIT_ANDROID_APP) && defined(D012_INSTALLER_BUILD)
        // The player's app makes the game's code on the phone from the disc
        // (d012_device_compile.cpp).
        .prepare_game = &prepare_game,
#elif defined(__linux__) && defined(D012_INSTALLER_BUILD)
        // A copy the Linux setup installed makes the game's code itself after
        // an update from the menu (d012_update_install.cpp).
        .prepare_game = &prepare_game,
#elif defined(_WIN32) && defined(D012_INSTALLER_BUILD)
        // A copy without its game code (the release's zip started by itself,
        // or a setup whose compile failed) makes it on the setup's screens
        // (d012_game_code.cpp).
        .prepare_game = &prepare_game,
#endif
        // A modded disc, switched on on the System page (d012_disc_mod.cpp).
        // After prepare_game, as GameProfile declares them: GCC refuses
        // designators out of order.
        .patched_disc = &d012::disc_mod::disc_for_this_start,

        // Battles pace their 30 Hz logic on two vblanks (main:0x08883F9C,
        // frame timer interval 2).
        .interpolation_thresholds = &kInterpolationThresholds,
        .frame_vblanks = 2u,

        // A USA console: English, confirm on cross.
        .system_language = 1u,
        .confirm_button = 1u,

        .sharp_textures = kSharpTextures,

        // The game's button symbols drawn as the gamepad's: Controls > Button
        // prompts (d012_button_prompts.cpp).
        .edited_textures = d012::button_prompt_textures(),
        .edit_texture = &d012::draw_button_prompts,
        .button_prompts = true,
        // Local versus: Controls > Player 2 (d012_versus.cpp).
        .second_player = true,

        .cheats = d012::builtin_cheats(),

        // The menu: its looks (the first the default), and what it says this
        // game does with the right stick, the mouse and L2 and R2 (d012_camera.cpp,
        // d012_bgm_playlist.cpp), and which of its text the font changes.
        .theme = &menu_themes().front(),
        .themes = menu_theme_choices(),
        .right_stick_camera = "the stick turns the camera in battle and on the world map, and up or down moves it "
                              "closer or further. A full push turns it as fast as the game's own camera speed "
                              "option; R3 recentres it in battle.",
        .mouse_camera = "The free camera in battle and the world map turn by these degrees, and moving the mouse up "
                        "or down moves the camera closer or further. Locked on, the mouse turns the camera as the "
                        "right stick does.",
        .extra_triggers = "In this game L2 and R2 switch the loading screen's D-pad between the menu music and the "
                          "battle music.",
        .font_preview_text = "Quick Battle  Cloud Strife  9,999 Gil  装備 アイテム",
        .font_note = "It changes the game's sentence text: descriptions, lists, help lines, the names you type, and "
                     "the music selector. Titles, fighter names, YES and NO, and battle tips are pictures and stay as "
                     "they are.",
        // Bloom (d012_bloom.cpp) leaves out what the game draws: the paused
        // game shows it one way only, so the menu shows these.
        .setting_pictures = setting_pictures(),
        .pause_credit = "PC recompilation by VCKing101, not affiliated with Square Enix.\n"
                        "DISSIDIA 012 [duodecim] FINAL FANTASY\n"
                        "\u00A9 2008, 2011 SQUARE ENIX CO., LTD. All Rights Reserved.",
    };
    return profile;
}

} // namespace portablekit
