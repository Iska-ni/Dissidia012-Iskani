// Battle replays that keep the port's own input (docs/port/replay-input-track.md):
// the track recorded beside the game's replay recorder, the save that
// writes a replay needing it as PCREPLAY.BIN in place of REPLAY.BIN, and its
// load and playback with the track's stick bytes.
//
// D012_REPLAY_TRACK=1 turns it on (off by default until the plan's step 8).
// Without it nothing here acts, and every replay is the game's REPLAY.BIN.
// D012_TRACE_REPLAY_TRACK=1 logs the recording's clocks and the playback's calls.
//
// MIT licence; see port/README.md.
#pragma once

#include "d012_replay_track.hpp"

#include "../decomp/guest.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace d012::replay {

[[nodiscard]] bool track_on();

// The dead-zone routine (main 0x08872138) is about to read the stick bytes at
// `in` for the raw pad whose stick vector is `out`. While the game records a
// battle, the bytes go into that fighter's slot at the recorder's clock.
void dead_zone_call(Guest *g, gaddr out, gaddr in);

// A battle camera's update took its input (d012_camera.cpp, camera_stick):
// `pad` is the logical pad the camera listens to (0 or 1), `input` whether
// the right stick or the mouse asked anything of it, and the four values what
// they asked. While the game records a battle, they go into that camera's
// slot at the recorder's clock.
void camera_input(Guest *g, int pad, bool input, float turn, float closer, float yaw, float look_closer);

// GameProfile::save_files: before a save is written. A replay whose battle
// needs its track becomes PCREPLAY.BIN, the game's data followed by the
// track, and replaces the slot's REPLAY.BIN; any other replay stays
// REPLAY.BIN and replaces the slot's PCREPLAY.BIN. The track is the battle
// just recorded, or the one loaded with the replay (Edit, then Save data).
void before_save(const std::string &folder, std::string &file, std::vector<std::uint8_t> &data,
                 std::string &replaces);

// GameProfile::save_files: before a replay loads, the file to read of those
// the save holds: REPLAY.BIN if it holds one, else PCREPLAY.BIN.
[[nodiscard]] std::string file_to_load(const std::string &folder, const std::string &file,
                                       const std::vector<std::string> &held_files);

// GameProfile::save_files: after a load. A PCREPLAY.BIN's track is checked
// (its version, CRC, key and bits, 3.3) and held for the playback, or the
// load refused with `reason`; a REPLAY.BIN drops any held track.
[[nodiscard]] bool after_load(const std::string &folder, const std::string &file,
                              std::span<const std::uint8_t> data, std::string &reason);

// While a saved replay plays with its track: the rules its battle was
// recorded with (the walk and the camera follow use them, whatever the
// settings are now). Null otherwise; a replay without a track plays by the
// game's bits.
[[nodiscard]] const Rules *playback_rules(Guest *g);

} // namespace d012::replay
