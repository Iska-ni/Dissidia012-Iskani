// A disc mod's own code, compiled on the player's machine.
//
// A disc mod (d012_disc_mod.cpp) patches some of the game's code. PortableKit
// runs each unit the patch changes on the interpreter until a compiled
// variant of exactly that patch exists, and lists the patch in learned.txt in
// the mod's code folder (data/disc-mods/<mod>.code/; host/patched_edition.hpp).
// At the next start this compiles what was learned into variants.<dll|so>
// there (d012_compile_game.cpp, run_mod), on the same screens as the game's
// own compile, before the game loads it. A mod's first session runs as
// before; from the second on, the units it has played through run compiled.
//
// D012_NO_MOD_CODE_COMPILE=1 skips it (the mod's code stays interpreted).
//
// MIT licence; see port/README.md.

#include "d012_mod_code.hpp"

#include "d012_compile_screens.hpp"

#include "hle/hle_common.hpp"
#include "install/user_data.hpp"
#include "patched_edition.hpp"
#include "profile.hpp"

#include <fstream>
#include <functional>
#include <iostream>
#include <string>

namespace d012::compile_game {
// d012_compile_game.cpp
int run_mod_code(const std::filesystem::path &code_dir, bool check_only,
                 std::function<void(const std::string &, unsigned)> listener, std::function<bool()> stop);
int needs_compile_code();
} // namespace d012::compile_game

namespace d012::mod_code {

void prepare(portablekit::install::InstallerUi *ui) {
    if (portablekit::env("NO_MOD_CODE_COMPILE") != nullptr) return;
    const std::filesystem::path disc = portablekit::patched::requested_disc();
    if (disc.empty()) return;
    const std::filesystem::path code_dir = portablekit::patched::code_directory_for(disc);
    std::error_code ec;
    if (!std::filesystem::is_regular_file(code_dir / "learned.txt", ec)) return;
    // Learned on another version of the mod prepared under the same name:
    // PortableKit drops it as the game starts, so there is nothing to compile.
    {
        std::string why;
        const auto edition = portablekit::patched::open(disc, why);
        std::ifstream learned(code_dir / "learned.txt", std::ios::binary);
        std::string first;
        std::getline(learned, first);
        if (!first.empty() && first.back() == '\r') first.pop_back();
        if (!edition || first != "# edition " + edition->identity) return;
    }
    const int check = compile_game::run_mod_code(code_dir, true, {}, {});
    if (check == 0) return;
    if (check != compile_game::needs_compile_code()) {
        std::cout << "[mod code] cannot check the mod's compiled code (see "
                  << portablekit::install::path_to_utf8(code_dir / "compile-build.log") << "); it runs as it is"
                  << std::endl;
        return;
    }
    const std::string name = portablekit::install::path_to_utf8(disc.stem());
    std::cout << "[mod code] " << name << " learned code that is not compiled yet: compiling it" << std::endl;
    const compile_screens::Result result = compile_screens::run(
        ui, "Compiling " + name + "'s code",
        [&code_dir](portablekit::install::InstallerUi *, const compile_screens::Hooks &hooks) {
            return compile_game::run_mod_code(code_dir, false, hooks.listener, hooks.stop);
        },
        "Compiling the mod's code");
    switch (result.outcome) {
    case compile_screens::Outcome::Done: std::cout << "[mod code] compiled" << std::endl; break;
    case compile_screens::Outcome::Cancelled:
        std::cout << "[mod code] cancelled: the mod's code runs interpreted this time" << std::endl;
        break;
    case compile_screens::Outcome::Failed:
        std::cout << "[mod code] the compile failed (" << result.message
                  << "): the mod's code runs interpreted this time" << std::endl;
        break;
    }
}

} // namespace d012::mod_code
