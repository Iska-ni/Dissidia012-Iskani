cmake_minimum_required(VERSION 3.20)
# The native PC port of Dissidia 012 Duodecim Final Fantasy (ULUS10566), on
# PortableKit. See README.md for the build and run steps.
project(D012Port VERSION 0.1.0 LANGUAGES C CXX)
# Windows programs carry version details (cmake/version_info.cmake, at the end).
if(WIN32)
    enable_language(RC)
endif()

get_filename_component(D012_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
# PortableKit is not a submodule here: it is a local clone (on its local
# "dissidia" branch), named by this cache variable.
set(D012_PORTABLEKIT_DIR "${D012_REPO_ROOT}/tools/local/port/PortableKit" CACHE PATH
    "PortableKit checkout to build against")
# Everything derived from the game stays out of port/: the AOT corpus
# (generated/), the overlay corpora (overlays/) and the game directory
# (game/) live here, under the repository's ignored build/.
set(D012_WORK_DIR "${D012_REPO_ROOT}/build/port" CACHE PATH
    "Directory for generated/, overlays/ and game/ (never committed)")

# The installer build: the program without the game's code, which the
# installer compiles on the player's PC from their disc into game-code/ beside
# the program (host/d012_game_code.cpp). It reads no generated/ or overlays/,
# so it builds without the game. Build it with llvm-mingw, the compiler the
# installer ships, so the program and the game code share one C++ runtime.
option(D012_INSTALLER_BUILD "Build the program without the game's code, for the installer" OFF)

set(PSPRECOMP_BUILD_TESTS OFF CACHE BOOL "Build reusable PSPRecomp tests")
# The sources are UTF-8 (PortableKit's menus and font samples have Japanese
# text). MSVC otherwise reads them in the PC's ANSI code page, and on a Windows
# set to Chinese, Japanese or Korean that stops the build (C2001). Set before
# PortableKit so its targets get it too.
if(MSVC)
    add_compile_options(/utf-8)
endif()
# Floating point the same on every machine: online play and replays compare
# results bit for bit. On 64-bit ARM (Android) clang fuses a * b + c into one
# instruction, rounded once, unless told not to; x86-64 builds have no such
# instruction to fuse into, so this matches them. Before PortableKit, so the
# game's code gets it too.
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)$" AND NOT MSVC)
    add_compile_options(-ffp-contract=off)
endif()
add_subdirectory("${D012_PORTABLEKIT_DIR}" portablekit)

# portablekit_add_game() reads <profile>/config/nids.csv for NIDs the
# framework does not name; the profile keeps its copy in port/config. The
# installer build's profile directory holds only that file, so a developer's
# corpus and overlays in D012_WORK_DIR are never built into it.
if(D012_INSTALLER_BUILD AND ANDROID)
    # The player's Android app: it carries no game code; the phone compiles
    # it from the player's disc (host/d012_device_compile.cpp, with
    # --compile-game's steps, host/d012_compile_game.cpp) into the app's
    # storage, where host/d012_game_code.cpp loads it. SDL's main stays
    # PortableKit's.
    set(d012_profile_dir "${CMAKE_BINARY_DIR}/installer-profile")
    set(d012_corpus NO_CORPUS)
    set(d012_game_code "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_game_code.cpp"
                       "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_compile_game.cpp"
                       "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_compile_screens.cpp"
                       "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_device_compile.cpp"
                       "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_mod_code.cpp")
elseif(D012_INSTALLER_BUILD)
    set(d012_profile_dir "${CMAKE_BINARY_DIR}/installer-profile")
    # PortableKit's main() becomes d012_portablekit_main, behind the port's
    # own, which adds --compile-game (host/d012_compile_game.cpp).
    set(d012_corpus NO_CORPUS HOST_MAIN_NAME d012_portablekit_main)
    set(d012_game_code "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_game_code.cpp"
                       "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_compile_game.cpp"
                       "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_compile_screens.cpp"
                       "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_linux_setup.cpp"
                       "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_mod_code.cpp")
else()
    set(d012_profile_dir "${D012_WORK_DIR}")
    set(d012_corpus)
    set(d012_game_code)
endif()
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/config/nids.csv" "${d012_profile_dir}/config/nids.csv" COPYONLY)

portablekit_add_game(D012Native ${d012_corpus}
    PROFILE_DIR "${d012_profile_dir}"
    SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_profile.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_hle.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_prx.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_data_install.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_data_install_rules.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_json.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_mod_manifest.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_mods.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_package_index.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_package_mods.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_model_memory.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_original_moves.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_original_moves_feature.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_gmo_motion.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_effect_package.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_dlc.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_dlc_packs.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_dlc_packs_plan.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_android_import.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_voices.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_voice_scenes.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_voices_menu.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_nintendo_stream.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_decomp_harness.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_decomp_bgm.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_decomp_pad.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_replay.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_replay_track.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_bgm_playlist.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_bloom.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_camera.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_split_view.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_versus.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_versus_menu.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_versus_rules.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_sync.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_input.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_net.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_battle_relay.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_where.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_online.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_online_menu.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_lobby_status.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_online_rules.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_rollback.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_comm_battle.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_brave_pool_guard.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_shape_ids.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_mod_abilities.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_summon_slot_guard.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_object_name_guard.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_manikin_look.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_manikin_rules.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_button_prompts.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_math_check.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_math.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_loading_layout.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_crash_report.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_test_switches.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_portable.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_ed25519.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_update_rules.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_update_install.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_updates.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_curl.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_disc_mod.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_discord_rules.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_discord.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_dialogs.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_cheats.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_ap_cheat.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_skill_pages.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_jecht_timing.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_title_quit.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_no_window.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_no_window_rules.cpp"
            ${d012_game_code})
target_include_directories(D012Native PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/host")
# stb_image for the save icons the dialogs draw (host/d012_dialogs.cpp), from PortableKit.
target_include_directories(D012Native PRIVATE "${D012_PORTABLEKIT_DIR}/third_party")
# d012::kVersion, the release's number (tools/port/release-version.txt, which
# both setups read too), for the menu's About section and the update check
# (host/d012_updates.cpp); kFromSource for a build that is not the setup's.
set(d012_version_file "${D012_REPO_ROOT}/tools/port/release-version.txt")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${d012_version_file}")
file(READ "${d012_version_file}" d012_version)
string(STRIP "${d012_version}" d012_version)
if(NOT d012_version MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+(-[a-z0-9.]+)?$")
    message(FATAL_ERROR "${d012_version_file} holds \"${d012_version}\", not a version like 0.5.4")
endif()
# An Android app is always a package (an APK), whichever way it was built:
# it updates by installing the next one, never with git.
if(D012_INSTALLER_BUILD OR ANDROID)
    set(d012_from_source false)
else()
    set(d012_from_source true)
endif()
# The public half of the key that signs releases (tools/port/release_signing.sh):
# a copy installs only an update signed with it. Without the file it offers none.
set(D012_UPDATE_KEY_FILE "${D012_REPO_ROOT}/tools/port/update-signing-key.txt" CACHE FILEPATH
    "The public key updates are signed with: 64 hexadecimal digits")
set(d012_update_key "")
if(EXISTS "${D012_UPDATE_KEY_FILE}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${D012_UPDATE_KEY_FILE}")
    file(READ "${D012_UPDATE_KEY_FILE}" d012_update_key)
    string(STRIP "${d012_update_key}" d012_update_key)
    string(LENGTH "${d012_update_key}" d012_update_key_length)
    if(NOT d012_update_key MATCHES "^[0-9a-f]+$" OR NOT d012_update_key_length EQUAL 64)
        message(FATAL_ERROR "${D012_UPDATE_KEY_FILE} does not hold a public key: 64 hexadecimal digits")
    endif()
endif()
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/d012_version.hpp" CONTENT
"#pragma once

// Generated by port/CMakeLists.txt from tools/port/release-version.txt.
namespace d012 {
inline constexpr const char *kVersion = \"${d012_version}\";
// True unless this is the setup's build (D012_INSTALLER_BUILD) or an Android
// app: a copy built from source updates with git, not with a setup.
inline constexpr bool kFromSource = ${d012_from_source};
// The public key updates are signed with (tools/port/update-signing-key.txt);
// empty when this build has none, and then no update is installed from the menu.
inline constexpr const char *kUpdateSigningKey = \"${d012_update_key}\";
}
")
target_include_directories(D012Native PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
# The dialogs' page titles' serif (host/d012_dialogs.cpp), compiled into the
# program so every copy has it: Goudy Bookletter 1911 by Barry Schwartz, SIL
# Open Font License 1.1 (fonts/GoudyBookletter1911-OFL.txt, which both setups
# ship with their licences).
set(d012_title_font "${CMAKE_CURRENT_SOURCE_DIR}/fonts/GoudyBookletter1911.ttf")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${d012_title_font}")
file(READ "${d012_title_font}" d012_title_font_hex HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," d012_title_font_bytes "${d012_title_font_hex}")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/d012_title_font.cpp" CONTENT
"// Generated by port/CMakeLists.txt from fonts/GoudyBookletter1911.ttf.
#include <cstddef>

namespace d012 {
extern const unsigned char kTitleFont[];
extern const std::size_t kTitleFontSize;
const unsigned char kTitleFont[] = {${d012_title_font_bytes}};
const std::size_t kTitleFontSize = sizeof(kTitleFont);
}
")
target_sources(D012Native PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated/d012_title_font.cpp")
# The menu's faces (GameProfile::theme, host/d012_profile.cpp), compiled into
# the program like the title's: Cinzel by Natanael Gama (titles) and Barlow by
# Jeremy Tribby (text, and Barlow Semi Condensed for the small capitals), SIL
# Open Font License 1.1 (fonts/Cinzel-OFL.txt, fonts/Barlow-OFL.txt, which the
# setups ship with their licences).
set(d012_menu_fonts_source "// Generated by port/CMakeLists.txt from fonts/.\n#include <cstddef>\n\nnamespace d012 {\n")
foreach(face IN ITEMS "Cinzel-SemiBold:kHeadingFont" "Barlow-Medium:kBodyFont" "BarlowSemiCondensed-SemiBold:kCapsFont")
  string(REPLACE ":" ";" face_parts "${face}")
  list(GET face_parts 0 face_file)
  list(GET face_parts 1 face_name)
  set(face_path "${CMAKE_CURRENT_SOURCE_DIR}/fonts/${face_file}.ttf")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${face_path}")
  file(READ "${face_path}" face_hex HEX)
  string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," face_bytes "${face_hex}")
  string(APPEND d012_menu_fonts_source
    "extern const unsigned char ${face_name}[];\nextern const std::size_t ${face_name}Size;\n"
    "const unsigned char ${face_name}[] = {${face_bytes}};\nconst std::size_t ${face_name}Size = sizeof(${face_name});\n")
endforeach()
string(APPEND d012_menu_fonts_source "}\n")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/d012_menu_fonts.cpp" CONTENT "${d012_menu_fonts_source}")
target_sources(D012Native PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated/d012_menu_fonts.cpp")
# The menu's pictures of the game for settings the paused game cannot show both
# ways (GameProfile::setting_pictures, host/d012_profile.cpp): menu/*.png, the
# port's own captures of the game.
set(d012_menu_pictures_source "// Generated by port/CMakeLists.txt from menu/.\n#include <cstddef>\n\nnamespace d012 {\n")
foreach(picture IN ITEMS "bloom-off:kBloomOffPicture" "bloom-on:kBloomOnPicture")
  string(REPLACE ":" ";" picture_parts "${picture}")
  list(GET picture_parts 0 picture_file)
  list(GET picture_parts 1 picture_name)
  set(picture_path "${CMAKE_CURRENT_SOURCE_DIR}/menu/${picture_file}.png")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${picture_path}")
  file(READ "${picture_path}" picture_hex HEX)
  string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," picture_bytes "${picture_hex}")
  string(APPEND d012_menu_pictures_source
    "extern const unsigned char ${picture_name}[];\nextern const std::size_t ${picture_name}Size;\n"
    "const unsigned char ${picture_name}[] = {${picture_bytes}};\nconst std::size_t ${picture_name}Size = sizeof(${picture_name});\n")
endforeach()
string(APPEND d012_menu_pictures_source "}\n")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/d012_menu_pictures.cpp" CONTENT "${d012_menu_pictures_source}")
target_sources(D012Native PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated/d012_menu_pictures.cpp")
# The recipe of Bartz's original moves (host/d012_original_moves_feature.cpp),
# compiled into the program so every copy builds the moves from the same one:
# online play needs both players' files the same. It holds no game data, only
# the moves' records and where each animation, effect and sound is on the
# player's own disc (docs/research/original-bartz.md).
set(d012_moves_recipe "${CMAKE_CURRENT_SOURCE_DIR}/features/bartz-original-moves.json")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${d012_moves_recipe}")
file(READ "${d012_moves_recipe}" d012_moves_recipe_hex HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," d012_moves_recipe_bytes "${d012_moves_recipe_hex}")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/d012_original_moves_recipe.cpp" CONTENT
"// Generated by port/CMakeLists.txt from features/bartz-original-moves.json.
#include <cstddef>

namespace d012 {
extern const unsigned char kOriginalMovesRecipe[];
extern const std::size_t kOriginalMovesRecipeSize;
const unsigned char kOriginalMovesRecipe[] = {${d012_moves_recipe_bytes}};
const std::size_t kOriginalMovesRecipeSize = sizeof(kOriginalMovesRecipe);
}
")
target_sources(D012Native PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated/d012_original_moves_recipe.cpp")
# The build of those moves must come to the same bytes on every machine, and
# its animation maths would not with fused multiply-adds: off for it wherever
# the compiler could fuse (GCC has no pragma for it; x86-64 fuses only when
# built for a newer processor, which a developer's own flags may ask for).
if(NOT MSVC)
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/host/d012_gmo_motion.cpp"
                                "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_original_moves.cpp"
                                PROPERTIES COMPILE_OPTIONS "-ffp-contract=off")
endif()
# The update check's HTTPS on Windows (host/d012_updates.cpp); libcurl is
# opened at run time elsewhere.
if(WIN32)
    target_link_libraries(D012Native PRIVATE winhttp)
endif()
# d012::source_hash(), the port's own source hashed (cmake/source_hash.cmake):
# online play checks both players run the same program. Remade whenever one of
# those files changes; only the one generated file is compiled again.
file(GLOB_RECURSE d012_hashed CONFIGURE_DEPENDS
     "${CMAKE_CURRENT_SOURCE_DIR}/host/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/host/*.hpp"
     "${CMAKE_CURRENT_SOURCE_DIR}/decomp/*.c" "${CMAKE_CURRENT_SOURCE_DIR}/decomp/*.h"
     "${CMAKE_CURRENT_SOURCE_DIR}/config/*" "${CMAKE_CURRENT_SOURCE_DIR}/portablekit-patches/*.patch"
     "${CMAKE_CURRENT_SOURCE_DIR}/features/*")
# The files' names too, written only when one is added or removed (the glob
# above is checked again at each build). Removing a file changes no file's
# time, so without this the hash kept counting it, as the 0.9.0 Linux setup did.
list(SORT d012_hashed)
list(JOIN d012_hashed "\n" d012_hashed_names)
set(d012_hashed_list "${CMAKE_CURRENT_BINARY_DIR}/generated/d012_source_hash_files.txt")
set(d012_hashed_before "")
if(EXISTS "${d012_hashed_list}")
    file(READ "${d012_hashed_list}" d012_hashed_before)
endif()
if(NOT d012_hashed_before STREQUAL "${d012_hashed_names}\n")
    file(WRITE "${d012_hashed_list}" "${d012_hashed_names}\n")
endif()
set(d012_source_hash "${CMAKE_CURRENT_BINARY_DIR}/generated/d012_source_hash.cpp")
add_custom_command(OUTPUT "${d012_source_hash}"
    COMMAND ${CMAKE_COMMAND} "-DROOT=${CMAKE_CURRENT_SOURCE_DIR}" "-DOUT=${d012_source_hash}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/source_hash.cmake"
    DEPENDS ${d012_hashed} "${d012_hashed_list}" "${CMAKE_CURRENT_SOURCE_DIR}/CMakeLists.txt"
            "${CMAKE_CURRENT_SOURCE_DIR}/cmake/source_hash.cmake"
    COMMENT "Hashing the port's source for online play"
    VERBATIM)
target_sources(D012Native PRIVATE "${d012_source_hash}")
# A release build (tools/local/port/build-d012-release, for the packaged
# folder of tools/port/package_deck.py) runs its recompiled code only, with no
# interpreter fallback unless D012_INTERPRETER is set (host/d012_portable.cpp).
if(PORTABLEKIT_RELEASE)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_portable.cpp" APPEND PROPERTY
        COMPILE_DEFINITIONS D012_RELEASE_BUILD=1)
endif()
if(D012_INSTALLER_BUILD)
    # The setup's build also says why and ends when the game cannot open its
    # window (host/d012_no_window.cpp); a developer's runs on without one. The
    # player's Android app installs updates from the menu
    # (host/d012_update_install.cpp); a developer's does not.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_portable.cpp"
                        "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_no_window.cpp"
                        "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_profile.cpp"
                        "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_device_compile.cpp"
                        "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_update_install.cpp" APPEND PROPERTY
        COMPILE_DEFINITIONS D012_INSTALLER_BUILD=1)
endif()
if(D012_INSTALLER_BUILD AND ANDROID)
    # What the phone's compile needs besides clang and lld
    # (tools/port/android_build.sh packs them): the recompiler, as a program in
    # the native library folder, and sdk/ (as the PC setups have it), which
    # goes into the APK's toolchain.tar.
    set(d012_sdk "${CMAKE_BINARY_DIR}/bin/android-toolchain/sdk")
    add_custom_target(D012Native_android_files ALL
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/bin/android-programs"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:psp_recomp>"
                "${CMAKE_BINARY_DIR}/bin/android-programs/libpsp_recomp.so"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${d012_sdk}/include/psprecomp"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${D012_PORTABLEKIT_DIR}/include/psprecomp/corpus_abi.hpp"
                "${D012_PORTABLEKIT_DIR}/include/psprecomp/allegrex_context.hpp" "${d012_sdk}/include/psprecomp"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${D012_PORTABLEKIT_DIR}/host/overlay_module.hpp" "${d012_sdk}/include"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${D012_PORTABLEKIT_DIR}/host/corpus_module.cpp.in" "${D012_PORTABLEKIT_DIR}/host/overlay_module.cpp.in"
                "${CMAKE_CURRENT_SOURCE_DIR}/config/dispatch-calls.txt"
                "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_math.cpp" "${d012_sdk}"
        VERBATIM)
    add_dependencies(D012Native_android_files psp_recomp D012Native)
    # A program Android runs from the native library folder: position
    # independent, and the same bytes from the same source (--compile-game's
    # key names it), so no build id.
    target_link_options(psp_recomp PRIVATE -Wl,--build-id=none)
endif()
if(D012_INSTALLER_BUILD AND NOT ANDROID)
    # A windowed program: started from a shortcut, no console opens behind the
    # game. What it prints goes to data/logs/ then (host/d012_portable.cpp).
    set_target_properties(D012Native PROPERTIES WIN32_EXECUTABLE TRUE)
    # What --compile-game needs beside the program, so bin/ is laid out as an
    # installation (the toolchain aside: D012_TOOLCHAIN_DIR, or toolchain/):
    # the recompiler, and in sdk/ the three headers the game's code includes,
    # the two entry-point templates, the dispatch calls and host/d012_math.cpp,
    # which --compile-game builds into each library of the game's code.
    # A target of its own, so a new psp_recomp is copied whether or not the
    # program relinks.
    set(d012_sdk "${CMAKE_BINARY_DIR}/bin/sdk")
    add_custom_target(D012Native_installer_files ALL
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:psp_recomp>" "${CMAKE_BINARY_DIR}/bin"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${d012_sdk}/include/psprecomp"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${D012_PORTABLEKIT_DIR}/include/psprecomp/corpus_abi.hpp"
                "${D012_PORTABLEKIT_DIR}/include/psprecomp/allegrex_context.hpp" "${d012_sdk}/include/psprecomp"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${D012_PORTABLEKIT_DIR}/host/overlay_module.hpp" "${d012_sdk}/include"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${D012_PORTABLEKIT_DIR}/host/corpus_module.cpp.in" "${D012_PORTABLEKIT_DIR}/host/overlay_module.cpp.in"
                "${CMAKE_CURRENT_SOURCE_DIR}/config/dispatch-calls.txt"
                "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_math.cpp" "${d012_sdk}"
        VERBATIM)
    add_dependencies(D012Native_installer_files psp_recomp D012Native)
    # --compile-game's key names the recompiler by its SHA-256. lld writes the
    # time of linking into a Windows program's header unless told not to, so
    # without this every release, built in a fresh folder, would ship a
    # recompiler with new bytes and every update would compile the game's
    # code again.
    if(WIN32 AND NOT MSVC)
        target_link_options(psp_recomp PRIVATE -Wl,--no-insert-timestamp)
    endif()
endif()

# Decompiled game functions (C), run as native overrides (port/decomp/). C is
# enabled in project() above: SDL3's CMake package compiles a C test program
# when PortableKit looks for it, under MinGW.
add_library(d012_decomp STATIC "${CMAKE_CURRENT_SOURCE_DIR}/decomp/bgm_table.c"
                               "${CMAKE_CURRENT_SOURCE_DIR}/decomp/bgm_selector.c"
                               "${CMAKE_CURRENT_SOURCE_DIR}/decomp/battle_camera.c"
                               "${CMAKE_CURRENT_SOURCE_DIR}/decomp/pad.c"
                               "${CMAKE_CURRENT_SOURCE_DIR}/decomp/pad_walk.c")
# The walk and the camera run in battle, where online play and rollback compare
# both copies bit for bit: no fused multiply-adds there either, as above.
if(NOT MSVC)
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/decomp/pad.c"
                                "${CMAKE_CURRENT_SOURCE_DIR}/decomp/pad_walk.c"
                                "${CMAKE_CURRENT_SOURCE_DIR}/decomp/battle_camera.c"
                                PROPERTIES COMPILE_OPTIONS "-ffp-contract=off")
endif()
target_link_libraries(D012Native PRIVATE d012_decomp)
if(WIN32)
    target_link_libraries(D012Native PRIVATE ws2_32)  # online play (host/d012_net.cpp)
endif()

# The Battle BGM Maker (bgm_maker/): a program of its own beside D012Native,
# for making battle music mods. It checks a mod with the game's own manifest
# rules (host/d012_mod_manifest.cpp, which the game builds too) and draws with
# PortableKit's copy of Dear ImGui; it has none of the game's code, so the
# installer ships it as it is. SDL3 and Vulkan are the targets
# portablekit_add_game() found above.
add_library(d012_manifest STATIC "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_json.cpp"
                                 "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_ed25519.cpp"
                                 "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_update_rules.cpp"
                                 "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_online_rules.cpp"
                                 "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_discord_rules.cpp"
                                 "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_versus_rules.cpp"
                                 "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_no_window_rules.cpp"
                                 "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_data_install_rules.cpp"
                                 "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_voice_scenes.cpp"
                                 "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_mod_manifest.cpp"
                                 "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_package_index.cpp"
                                 "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_nintendo_stream.cpp"
                                 "${CMAKE_CURRENT_SOURCE_DIR}/bgm_maker/model.cpp"
                                 "${CMAKE_CURRENT_SOURCE_DIR}/bgm_maker/names.cpp"
                                 "${CMAKE_CURRENT_SOURCE_DIR}/bgm_maker/checks.cpp"
                                 "${CMAKE_CURRENT_SOURCE_DIR}/bgm_maker/saving.cpp"
                                 "${CMAKE_CURRENT_SOURCE_DIR}/bgm_maker/psp_iso.cpp")
target_compile_features(d012_manifest PUBLIC cxx_std_20)
target_include_directories(d012_manifest PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/host" "${CMAKE_CURRENT_SOURCE_DIR}/bgm_maker")

set(d012_imgui "${D012_PORTABLEKIT_DIR}/third_party/imgui")
# A desktop tool: the Android app has no BGM Maker.
if(NOT ANDROID)
add_executable(BgmMaker WIN32
    "${CMAKE_CURRENT_SOURCE_DIR}/bgm_maker/main.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/bgm_maker/app.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/bgm_maker/audio_file.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/bgm_maker/cli.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/bgm_maker/decoder.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/bgm_maker/importer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/bgm_maker/input_script.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/bgm_maker/launcher.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/bgm_maker/measurer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/bgm_maker/mods_folder.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/bgm_maker/player.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/bgm_maker/psp_export.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/bgm_maker/suggest.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/bgm_maker/tab_check.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/bgm_maker/tab_loops.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/bgm_maker/tab_music.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/bgm_maker/theme.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/bgm_maker/waveform.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/bgm_maker/widgets.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/bgm_maker/window.cpp"
    "${d012_imgui}/imgui.cpp"
    "${d012_imgui}/imgui_draw.cpp"
    "${d012_imgui}/imgui_tables.cpp"
    "${d012_imgui}/imgui_widgets.cpp"
    "${d012_imgui}/backends/imgui_impl_sdl3.cpp"
    "${d012_imgui}/backends/imgui_impl_vulkan.cpp")
target_include_directories(BgmMaker PRIVATE "${d012_imgui}" "${d012_imgui}/backends"
                                            "${D012_PORTABLEKIT_DIR}/third_party")
target_link_libraries(BgmMaker PRIVATE d012_manifest SDL3::SDL3 Vulkan::Vulkan Threads::Threads)
# The game's FFmpeg, so a file reads the same in the tool and the game. Its
# target is PortableKit's (portablekit_use_ffmpeg() reads variables set in
# PortableKit's own directory, so the target is linked here as it is).
if(NOT TARGET portablekit_ffmpeg)
    message(FATAL_ERROR "BgmMaker needs PortableKit's FFmpeg (PORTABLEKIT_FFMPEG=bundled or system)")
endif()
target_link_libraries(BgmMaker PRIVATE portablekit_ffmpeg)
set_target_properties(BgmMaker PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
if(D012_INSTALLER_BUILD)
    # Beside the installed game, whose data/ is always there.
    target_compile_definitions(BgmMaker PRIVATE D012_INSTALLER_BUILD=1)
endif()
if(PORTABLEKIT_RELEASE AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # Its libraries (SDL3, FFmpeg) from lib/ beside it, as D012Native's
    # (PortableKit's portablekit_add_game): tools/port/linux_bgm_maker.sh.
    set_target_properties(BgmMaker PROPERTIES BUILD_WITH_INSTALL_RPATH TRUE INSTALL_RPATH "$ORIGIN/lib")
endif()
# The DLLs it runs with, in bin/ even when only BgmMaker is built.
if(WIN32 AND TARGET SDL3::SDL3-shared)
    add_custom_command(TARGET BgmMaker POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:SDL3::SDL3-shared>" "$<TARGET_FILE_DIR:BgmMaker>")
endif()
if(MINGW)
    get_filename_component(d012_toolchain_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
    foreach(runtime_dll libc++.dll libunwind.dll)
        if(EXISTS "${d012_toolchain_bin}/${runtime_dll}")
            add_custom_command(TARGET BgmMaker POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "${d012_toolchain_bin}/${runtime_dll}"
                        "$<TARGET_FILE_DIR:BgmMaker>")
        endif()
    endforeach()
endif()
endif()  # NOT ANDROID

# The public online server (server/CMakeLists.txt), which also builds on its
# own: nothing of the game, so no player's build needs it.
option(D012_BUILD_SERVER "Also build dissidia012-server, the public online server" OFF)
if(D012_BUILD_SERVER AND NOT ANDROID)
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/server" server)
    set_target_properties(dissidia012-server PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endif()

# The port's own tests (tools/port/pk_ctest.cmd <build dir>): the manifest
# rules (with tests/manifest_cases.json, which the Python tool's tests run
# too), the package index plan, the JSON writer, and the BGM Maker's model,
# names, saving and loop suggester. No game needed.
enable_testing()
add_executable(d012_tests "${CMAKE_CURRENT_SOURCE_DIR}/tests/d012_tests.cpp"
                          "${CMAKE_CURRENT_SOURCE_DIR}/bgm_maker/suggest.cpp")
target_link_libraries(d012_tests PRIVATE d012_manifest Threads::Threads)
# The battle relay's STATUS packets (it builds without PortableKit).
target_sources(d012_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_battle_relay.cpp"
                                  "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_where.cpp"
                                  "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_dlc_packs_plan.cpp"
                                  "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_manikin_rules.cpp"
                                  # The replay track's format and checks (they need no guest).
                                  "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_replay_track.cpp"
                                  # The cheat engine, to run the battle cheats' codes.
                                  "${D012_PORTABLEKIT_DIR}/host/cheats/cwcheat.cpp")
# The builder of Bartz's original moves: its tests need no game files.
set(d012_original_moves_sources "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_original_moves.cpp"
                                "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_gmo_motion.cpp"
                                "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_effect_package.cpp")
target_sources(d012_tests PRIVATE ${d012_original_moves_sources})
target_include_directories(d012_tests AFTER PRIVATE "${D012_PORTABLEKIT_DIR}/host")
# PortableKit's record of which guest RAM was written (save states, netcode
# review 4.4), when the runtime is part of this build.
if(TARGET psprecomp_core)
    target_link_libraries(d012_tests PRIVATE psprecomp_core)
    target_compile_definitions(d012_tests PRIVATE D012_TESTS_GUEST_MEMORY=1)
endif()
if(WIN32)
    target_link_libraries(d012_tests PRIVATE ws2_32)
endif()
target_compile_definitions(d012_tests PRIVATE D012_TESTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests")
set_target_properties(d012_tests PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
add_test(NAME d012_tests COMMAND d012_tests)
# A developer's checks of that builder against the Python one
# (tools/original_moves.py), with the game's own files as
# tools/original_moves_refs.py writes them; built only when asked for
# (--target check_original_moves) and no part of the test run.
add_executable(check_original_moves EXCLUDE_FROM_ALL "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_original_moves.cpp"
                                                     ${d012_original_moves_sources})
add_executable(check_gmo_motion EXCLUDE_FROM_ALL "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_gmo_motion.cpp"
                                                 "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_gmo_motion.cpp")
add_executable(check_effect_package EXCLUDE_FROM_ALL "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_effect_package.cpp"
                                                     "${CMAKE_CURRENT_SOURCE_DIR}/host/d012_effect_package.cpp")
foreach(check check_original_moves check_gmo_motion check_effect_package)
    target_link_libraries(${check} PRIVATE d012_manifest)
    target_include_directories(${check} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/host")
    set_target_properties(${check} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endforeach()

# The programs a player runs or a setup ships carry Windows version details:
# name, publisher and the release's version.
if(WIN32)
    include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/version_info.cmake")
    d012_version_info(D012Native "Dissidia 012 PC port")
    d012_version_info(psp_recomp "Dissidia 012 PC port: the game code recompiler")
    if(TARGET BgmMaker)
        d012_version_info(BgmMaker "Dissidia 012 PC port: Battle BGM Maker")
    endif()
endif()
