// The port's input saved with a battle replay (docs/port/replay-input-track.md):
// the track that follows the game's 48,800 bytes in a PCREPLAY.BIN, its key
// and its checks. Plain functions on bytes, with no guest access, so
// d012_tests can run them. MIT licence; see port/README.md.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace d012::replay {

// REPLAY.BIN's plaintext: the save code's two words and padding, then the
// replay object from +0x0000 to +0xBDB8 (docs/research/replay-module.md 5).
inline constexpr std::size_t kNativeSize = 0xBEA0u;
inline constexpr std::uint32_t kNativeMagic = 0x20081106u;
// Each fighter's 5,400 records of up to 255 frames: no replay is longer.
inline constexpr std::uint32_t kMaxFrames = 5400u * 255u;

// This layout (4.3), and the walk and camera maths it was recorded with
// (3.7). A build plays every version up to its own and refuses a newer one.
inline constexpr std::uint16_t kFormatVersion = 1u;
inline constexpr std::uint16_t kRulesVersion = 1u;

// Rules::switches.
inline constexpr std::uint32_t kAnalogWalk = 1u;   // battle fighters walked by the port's stick
inline constexpr std::uint32_t kStickCamera = 2u;  // the right-stick camera
inline constexpr std::uint32_t kMouseCamera = 4u;  // the mouse camera

// The rules the battle ran with. A playback uses these, whatever the
// player's settings are then.
struct Rules {
    std::uint32_t switches = 0u;
    float dead_zone = 0.1f;         // the analog walk's radial dead zone, a fraction of the nub's range
    float follow_degrees = 0.0f;    // the camera follow's dead zone, degrees each side
    float game_dead_zone = 100.0f;  // the pad manager's (+0x258): where the game's direction bits start
    bool operator==(const Rules &) const = default;
};

// One fighter's left stick in a frame: the two bytes the dead-zone routine
// (main 0x08872138) got from that frame's poll. Not present for a pad with no
// stick (it gets 127.5) or a frame that was not seen.
struct StickSlot {
    std::uint8_t present = 0u;
    std::uint8_t x = 0u;
    std::uint8_t y = 0u;
    bool operator==(const StickSlot &) const = default;
};

// The camera of one logical pad in a frame: what the right stick and the
// mouse asked of it, after the player's camera settings (d012_camera.cpp,
// camera_stick). Present when the port drove that camera that frame.
struct CameraSlot {
    std::uint8_t present = 0u;
    float turn = 0.0f;
    float closer = 0.0f;
    float yaw = 0.0f;          // the mouse's direct degrees
    float look_closer = 0.0f;  // and its closer degrees
    bool operator==(const CameraSlot &) const = default;
};

struct Track {
    std::uint16_t rules_version = kRulesVersion;
    Rules rules;
    std::uint64_t key = 0u;     // native_key of the replay it belongs to
    std::uint32_t frames = 0u;  // the recorder's clock at the save (+0xBDAC)
    std::string identity;       // what else must match (3.1's proposal); empty for now
    // A slot a frame, from frame 0; a shorter stream is padded with slots
    // not present, a longer one is cut at `frames`.
    std::array<std::vector<StickSlot>, 2> sticks;
    std::array<std::vector<CameraSlot>, 2> cameras;
};

// The track's bytes (4.3), little-endian, ended by a CRC-32.
[[nodiscard]] std::vector<std::uint8_t> encode(const Track &track);
// The CRC-32 (IEEE) that ends it.
[[nodiscard]] std::uint32_t crc32(std::span<const std::uint8_t> bytes);

enum class Decoded { Ok, Broken, Newer };
struct DecodeResult {
    Decoded status = Decoded::Broken;
    Track track;
    std::string reason;
};
[[nodiscard]] DecodeResult decode(std::span<const std::uint8_t> bytes);

// Whether `native` is a REPLAY.BIN's plaintext: its size, the save code's two
// words and the format word.
[[nodiscard]] bool is_native(std::span<const std::uint8_t> native);
// The frames recorded (+0xBDAC), from a native plaintext.
[[nodiscard]] std::optional<std::uint32_t> native_frames(std::span<const std::uint8_t> native);
// The key of 3.3: a 64-bit hash of the format word and set-up, both fighters'
// records up to their counts, the counts, the frames and the player's side.
// Camera Edit and Save data leave all of these as they were. None when the
// counts are out of range.
[[nodiscard]] std::optional<std::uint64_t> native_key(std::span<const std::uint8_t> native);
// A fighter's four stick-direction bits each frame, from its records: bit 0
// up, 1 down, 2 left, 3 right. None when its runs do not add up to the
// frames recorded.
[[nodiscard]] std::optional<std::vector<std::uint8_t>> native_directions(std::span<const std::uint8_t> native,
                                                                         int fighter);
// The same four bits from a stick's two bytes, as the game's dead-zone
// routine sets them.
[[nodiscard]] std::uint8_t stick_directions(std::uint8_t x, std::uint8_t y, float game_dead_zone);

// The third check of 3.3: the track has the native part's frames, and each
// present stick slot's bytes give that frame's native bits. `why` says where
// it fails.
[[nodiscard]] bool bits_match(const Track &track, std::span<const std::uint8_t> native, std::string &why);

// 3.4: whether the battle needs its track, because the native bits alone
// would not replay it: a fighter's stick past the analog walk's dead zone
// while the analog walk was on, or a camera turned by the right stick or the
// mouse. `why` says which.
[[nodiscard]] bool needed(const Track &track, std::string &why);

} // namespace d012::replay
