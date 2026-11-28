// See d012_data_install_rules.hpp. MIT licence; see port/README.md.

#include "d012_data_install_rules.hpp"

#include <cstddef>
#include <string_view>

namespace d012::data_install_rules {
namespace {

char lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

bool same_text(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (lower(a[i]) != lower(b[i])) return false;
    return true;
}

bool letter(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }
bool digit(char c) { return c >= '0' && c <= '9'; }

// "ULUS10566Data": a disc id and "Data".
bool install_folder(std::string_view name) {
    if (name.size() != 13u || !same_text(name.substr(9u), "data")) return false;
    for (std::size_t i = 0; i < 4u; ++i)
        if (!letter(name[i])) return false;
    for (std::size_t i = 4u; i < 9u; ++i)
        if (!digit(name[i])) return false;
    return true;
}

} // namespace

std::string_view install_folder_of(std::string_view path) {
    // The device ("ms0:", "fatms0:") and any slashes before PSP.
    if (const std::size_t colon = path.find(':'); colon != std::string_view::npos) path.remove_prefix(colon + 1u);
    while (!path.empty() && path.front() == '/') path.remove_prefix(1u);
    constexpr std::string_view kSaveData = "psp/savedata/";
    if (path.size() <= kSaveData.size() || !same_text(path.substr(0, kSaveData.size()), kSaveData)) return {};
    path.remove_prefix(kSaveData.size());
    const std::string_view folder = path.substr(0, path.find('/'));
    return install_folder(folder) ? folder : std::string_view{};
}

bool is_install_path(std::string_view path) { return !install_folder_of(path).empty(); }

bool offered(const char *value) {
    return value != nullptr && *value != '\0' && std::string_view(value) != "0";
}

} // namespace d012::data_install_rules
