// The game's Data Install, off (docs/port/data-install.md).
//
// On a PSP, Extras > Data Install copies part of PACKAGE.BIN to the memory
// stick (ms0:/PSP/SAVEDATA/<disc id>Data/DISSINST.DAT, through the disc's
// LIBSUPPREACC.PRX) so that loads come from the stick. The port reads the
// whole disc image into memory already, so it gains nothing, and a game with
// that install in place goes white after New Game's opening movie, where the
// Moogle's tutorial should start.
//
// So the port does two things:
// - Choosing Data Install says it is not needed and goes back to Extras. The
//   install screens are the extra overlay, which the title's exit (menu
//   0x08ABBE74) starts through main 0x08933DB0, the overlay-mode task, with
//   mode 0 (Data Install) or 1 (the row the US disc hides). When the install
//   screens end they call it with mode 4, which brings the title back on
//   Extras (menu 0x08ABC158). The port passes mode 4 in place of 0 and 1, so
//   the game takes that way back at once and never loads the extra overlay.
// - The install's folder is not there for the game: getstat, open and dopen of
//   it and of its files answer "not found", which is what the game finds on a
//   memory stick without one (one getstat of the folder at start). An install
//   made by an earlier version is left on the disk, unused.
//
// D012_DATA_INSTALL=1: the game's own Data Install, as on a PSP.
// MIT licence; see port/README.md.

#include "d012_data_install.hpp"

#include "d012_data_install_rules.hpp"
#include "d012_decomp_harness.hpp"

#include "hle/hle_common.hpp"
#include "profile.hpp"

#if defined(PORTABLEKIT_HAS_RENDERER)
#include "ui/message_dialog.hpp"
#endif

#include "psprecomp/common.hpp"
#include "psprecomp/runtime.hpp"

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <system_error>
#include <utility>

namespace d012::data_install {
namespace {

using portablekit::arg;
using portablekit::kernel;
using psprecomp::AllegrexContext;
using psprecomp::Runtime;

constexpr std::uint32_t kOverlayMode = 0x08933DB0u; // main: starts the overlay-mode task (object, mode)
constexpr std::uint32_t kInstallMode = 0u;          // the extra overlay: Data Install
constexpr std::uint32_t kHiddenRowMode = 1u;        // the extra overlay: the row the US disc hides
constexpr std::uint32_t kBackToExtras = 4u;         // the install screens' own way back
constexpr std::uint32_t kNotFound = 0x80010002u;    // SCE_ERROR_ERRNO_ENOENT

// IoFileMgrForUser calls that name a path in a0.
constexpr std::uint32_t kGetstat = 0xACE946E8u;
constexpr std::uint32_t kOpen = 0x109F50BCu;
constexpr std::uint32_t kOpenAsync = 0x89AA9906u;
constexpr std::uint32_t kDopen = 0xB29DDF9Cu;

bool offered() { return data_install_rules::offered(std::getenv("D012_DATA_INSTALL")); }

void say_not_needed() {
    std::cout << "[install] Data Install chosen: not needed here; back to Extras" << std::endl;
#if defined(PORTABLEKIT_HAS_RENDERER)
    portablekit::ui::MessageRequest request;
    request.text = "Data Install is not needed:\nthe game reads the whole disc into memory.";
    (void)portablekit::ui::open_game_message(std::move(request), {});
#endif
}

// main 0x08933DB0(object, mode): the game's, but for the install's modes,
// which go back to Extras instead.
void overlay_mode(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    GuestRegs regs{};
    for (int i = 0; i < 8; ++i) regs.a[i] = in.gpr[4 + i];
    if (regs.a[1] == kInstallMode || regs.a[1] == kHiddenRowMode) {
        regs.a[1] = kBackToExtras;
        say_not_needed();
    }
    decomp::call_original(g, kOverlayMode, regs);
    out.v0 = regs.v0;
}

// Says once that the folder is kept from the game, and whether an install is
// in it.
void tell(const std::string &guest_path) {
    static bool told = false;
    if (told) return;
    told = true;
    const std::string folder(data_install_rules::install_folder_of(guest_path));
    std::error_code ec;
    const std::filesystem::path &ms0 = portablekit::memory_stick_path();
    const bool there = !ms0.empty() && std::filesystem::exists(ms0 / "PSP" / "SAVEDATA" / folder, ec);
    std::cout << "[install] Data Install is off: the game does not see " << folder
              << (there ? " (an install made before is there, unused)" : "")
              << "; D012_DATA_INSTALL=1 for the game's own" << std::endl;
}

void hide_install_folder(portablekit::HleRegistrar &hle, std::uint32_t nid) {
    const portablekit::HleFunction stock = hle.bound_function("IoFileMgrForUser", nid);
    if (!stock) return;
    hle.bind("IoFileMgrForUser", nid, [stock](Runtime &rt, AllegrexContext &ctx) {
        const std::string path = portablekit::read_cstring(rt.memory(), arg(ctx, 0), 256u);
        if (!data_install_rules::is_install_path(path)) return stock(rt, ctx);
        tell(path);
        kernel().finish(ctx, kNotFound);
    });
}

struct Overrides {
    Overrides() {
        if (offered()) return;
        static const decomp::Override overrides[] = {
            {kOverlayMode, "data_install_overlay_mode", decomp::Module::Main, decomp::Returns::Nothing,
             &overlay_mode},
        };
        decomp::add_overrides(overrides, sizeof overrides / sizeof overrides[0], true);
    }
} overrides;

} // namespace

void install(portablekit::HleRegistrar &hle) {
    if (offered()) {
        std::cout << "[install] D012_DATA_INSTALL: the game's own Data Install, as on a PSP" << std::endl;
        return;
    }
    for (const std::uint32_t nid : {kGetstat, kOpen, kOpenAsync, kDopen}) hide_install_folder(hle, nid);
}

} // namespace d012::data_install
