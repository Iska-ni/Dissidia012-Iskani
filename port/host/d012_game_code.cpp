// The installer build (D012_INSTALLER_BUILD): a program that carries none of
// the game's code. The installer recompiles it on the player's PC from their
// own disc and puts it beside the program:
//
//   <folder>/game-code/main.dll        the main executable's corpus, a corpus
//                                      library (PortableKit's
//                                      host/corpus_library.hpp)
//   <folder>/game-code/overlays/*.dll  the overlay libraries, found through
//                                      D012_OVERLAY_DIR (host/d012_portable.cpp)
//
// On Linux they are main.so and overlays/*.so.
//
// In the Android app the folder is game-code/ in the app's own storage,
// where the phone compiles the game's code (host/d012_device_compile.cpp).
//
// D012_GAME_CODE_DIR names another folder. PortableKit calls
// register_generated_functions() where a port's build would have linked the
// corpus (portablekit_add_game(... NO_CORPUS)).
//
// On Windows and Linux a copy without game-code/main.dll (main.so) makes it
// itself before the game's code loads (prepare_at_start, the profile's
// prepare_game): the release's zip unpacked and started by itself, which no
// setup or launcher compiled, a copy whose setup compile failed, or on Linux
// the copy the AppImage's setup screens just installed
// (d012_linux_setup.cpp). The first start's own setup screens ask for the
// disc and then compile, as the setup does; a copy whose disc is set up
// already compiles on those screens at its next start. A copy whose
// game-code/ was made for another version (a new zip unpacked over an older
// one, a newer setup run into its folder) compiles again at its start too:
// every start asks the compile's keys first, as the Android app does. On
// Linux a compile at a start then refreshes the setup's menu entry, so the
// desktop shows the icon the compile wrote.
//
// MIT licence; see port/README.md.

#include "app_paths.hpp"
#include "corpus_library.hpp"
#include "install/installer.hpp"
#include "install/user_data.hpp"
#include "profile.hpp"

#include "psprecomp/corpus_abi.hpp"

#include "d012_compile_screens.hpp"
#if defined(__linux__) && !defined(PORTABLEKIT_ANDROID_APP)
#include "d012_linux_setup.hpp"
#endif

#include <SDL3/SDL.h>

#include <cstdlib>
#include <filesystem>
#include <functional>
#include <iostream>
#include <string>

#if !defined(PORTABLEKIT_ANDROID_APP)
namespace d012::compile_game {
// host/d012_compile_game.cpp: --compile-game's steps in this process.
int run_here(bool check_only, std::function<void(const std::string &, unsigned)> listener,
             std::function<bool()> stop);
// What run_here returns with check_only when the code must be made again.
int needs_compile_code();
}
#endif

namespace d012::game_code {

namespace {

const char *game_code_override() {
    const char *dir = std::getenv("D012_GAME_CODE_DIR");
    return dir != nullptr && *dir != '\0' ? dir : nullptr;
}

} // namespace

std::filesystem::path directory() {
    if (const char *dir = game_code_override())
        return std::filesystem::path(std::u8string(dir, dir + std::char_traits<char>::length(dir)));
#if defined(PORTABLEKIT_ANDROID_APP)
    return portablekit::install::user_data_directory() / "game-code";
#else
    return portablekit::executable_directory() / "game-code";
#endif
}

namespace {

void say(const std::string &message) {
    std::cerr << "[game-code] " << message << "\n";
    // The program is started from a shortcut, with no console to read.
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Dissidia 012 (PC port)", message.c_str(), nullptr);
}

} // namespace

#if !defined(PORTABLEKIT_ANDROID_APP)

// The main executable's corpus library.
#if defined(_WIN32)
constexpr const char *kMainLibrary = "main.dll";
#else
constexpr const char *kMainLibrary = "main.so";
#endif

bool prepare_at_start(portablekit::install::InstallerUi *given, const std::filesystem::path &,
                      const std::filesystem::path &) {
    // Another folder (a developer's test) is not one --compile-game writes.
    if (game_code_override() != nullptr) return true;
    std::error_code ec;
    const bool made = std::filesystem::is_regular_file(directory() / kMainLibrary, ec);
    if (made) {
        // Made for another version, or from another disc: a new version's
        // zip unpacked over an older copy keeps the older game-code/. The
        // compile's own check says (its keys, game-code/key.txt): it reads
        // the disc's overlays and hashes the tools, about a second.
        const int check = compile_game::run_here(true, {}, {});
        if (check == 0) return true;
        if (check != compile_game::needs_compile_code()) {
            // The disc moved, or a tool is missing: the code there is used,
            // as before this check.
            std::cout << "[game-code] cannot check the game's code (see game-code-build.log); using it as it is"
                      << std::endl;
            return true;
        }
        std::cout << "[game-code] the game's code was made for another version: compiling it again" << std::endl;
    } else {
        std::cout << "[game-code] " << (directory() / kMainLibrary).string()
                  << " is missing: compiling the game's code from the disc" << std::endl;
    }
    // The setup's screens when the first start's setup asks, or our own.
    const compile_screens::Result result = compile_screens::run(
        given, made ? "Making the game's code for this version" : "Making the game's code from your disc",
        [](portablekit::install::InstallerUi *, const compile_screens::Hooks &hooks) {
            return compile_game::run_here(false, hooks.listener, hooks.stop);
        });
    if (result.outcome == compile_screens::Outcome::Done) {
#if defined(__linux__)
        d012::linux_setup::refresh_menu_entry();
#endif
        return true;
    }
    if (result.outcome == compile_screens::Outcome::Failed)
        portablekit::install::report_problem(
            "The game could not be made",
            "Making the game's code from your disc did not succeed:\n\n" + result.message +
                "\n\nStart the game again to try again. The log is game-code-build.log in the game's folder.",
            false);
    return false;
}

#endif

} // namespace d012::game_code

namespace psprecomp {

void register_generated_functions(CorpusRuntime &runtime) {
#if defined(_WIN32)
    const std::filesystem::path library = d012::game_code::directory() / "main.dll";
#else
    const std::filesystem::path library = d012::game_code::directory() / "main.so";
#endif
    std::error_code ec;
    if (!std::filesystem::is_regular_file(library, ec)) {
#if defined(PORTABLEKIT_ANDROID_APP)
        // The app makes it before this (host/d012_device_compile.cpp).
        std::cerr << "[game-code] " << library.string() << " is missing" << std::endl;
        return;
#endif
        d012::game_code::say("The game's code is not compiled yet (" + library.string() +
                             " is missing).\nRun the setup again to compile it from your disc.");
        return;
    }
    std::string error;
    const auto corpus =
        portablekit::open_corpus_library(library, portablekit::game().executable_sha256, error);
    if (!corpus) {
        d012::game_code::say("The compiled game code in " + library.string() + " cannot be used: " + error +
                             "\nRun the setup again to compile it from your disc.");
        return;
    }
    corpus->register_all(runtime);
    std::cout << "[game-code] " << library.string() << std::endl;
}

} // namespace psprecomp
