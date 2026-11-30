#pragma once

// A battle's report to the server (docs/port/netcode-review.md, 4.1): after a
// Play online battle, a copy whose player turned on "Send diagnostic network
// battle logs to the server" (Network page; off by default) sends the server
// one line of numbers about the battle's connection, so battles that went
// straight between the two players show in the server's log too. The line has
// no address, nickname or input: the battle's random tag, the copy's platform
// and version, and counts and times (d012_net.cpp builds it). The server logs
// it as it came, without the address it came from.
//
// - REPORT, a copy to the server's battle relay port: "D0NR", u8 the format
//   (1), then the line: ASCII letters, digits, space and "=./_-,:" only, at
//   most kLongest bytes. Its own four letters, not the battle link's "D0NL",
//   so a server from before reports drops it at once (its relay would pass an
//   unknown "D0NL" kind on to other copies).
//
// The server program and the game both build this; it needs nothing else.
// MIT licence; see port/README.md.

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace d012::net::battle_report {

inline constexpr char kMagic[4] = {'D', '0', 'N', 'R'};
inline constexpr std::uint8_t kFormat = 1u;
inline constexpr std::size_t kHead = 5u;
inline constexpr std::size_t kLongest = 600u;

inline bool allowed(char c) {
    // strchr finds a zero byte too (the string's end), so that is ruled out first.
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
           (c != '\0' && std::strchr(" =./_-,:", c) != nullptr);
}

// The packet for `line`, its characters limited to the allowed ones (any
// other becomes '_') and cut to kLongest.
inline std::string packet(std::string_view line) {
    std::string out(kMagic, 4u);
    out.push_back(static_cast<char>(kFormat));
    for (const char c : line.substr(0u, kLongest)) out.push_back(c != '\0' && allowed(c) ? c : '_');
    return out;
}

// The line of a REPORT packet, or none when `data` is not one: another
// magic or format, nothing after the head, too long, or a character outside
// the allowed ones.
inline std::optional<std::string> read(const std::uint8_t *data, std::size_t size) {
    if (size <= kHead || std::memcmp(data, kMagic, 4u) != 0 || data[4] != kFormat) return std::nullopt;
    if (size - kHead > kLongest) return std::nullopt;
    std::string line(reinterpret_cast<const char *>(data + kHead), size - kHead);
    for (const char c : line)
        if (!allowed(c)) return std::nullopt;
    return line;
}

// The server's limit on reports: at most kEach from one address and kAll in
// all each minute, and a line the same address sent in the last minute (a
// copy says it twice, since a datagram may be lost) is not taken again.
class Limiter {
public:
    static constexpr std::uint32_t kEach = 6u;
    static constexpr std::uint32_t kAll = 600u;

    // Whether a report from `address` (any number for it) with `line`, at
    // `now` in seconds, is taken.
    bool take(std::uint32_t address, const std::string &line, double now) {
        if (now - began_ >= 60.0) {
            began_ = now;
            all_ = 0u;
            from_.clear();
        }
        From &from = from_[address];
        if (from.lines.count(line) != 0u) return false;
        if (from.count >= kEach || all_ >= kAll) return false;
        ++from.count;
        ++all_;
        from.lines.emplace(line, now);
        return true;
    }

private:
    struct From {
        std::uint32_t count = 0u;
        std::map<std::string, double> lines;
    };
    double began_ = -1.0e9;
    std::uint32_t all_ = 0u;
    std::map<std::uint32_t, From> from_;
};

} // namespace d012::net::battle_report
