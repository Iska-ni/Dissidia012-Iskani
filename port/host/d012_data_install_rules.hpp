#pragma once

// The game's Data Install, off in the port (d012_data_install.cpp): which
// paths are the install's, and the switch that brings it back. Here, with no
// game, so d012_tests checks them.
// MIT licence; see port/README.md.

#include <string_view>

namespace d012::data_install_rules {

// Whether `path` (a guest path, any device: "ms0:/PSP/SAVEDATA/ULUS10566Data",
// ".../ULUS10566Data/DISSINST.DAT") is the Data Install's folder or a file in
// it: a folder of SAVEDATA named by a disc id (four letters, five digits) and
// "Data". The game's saves ("ULUS10566GameData00") are not.
[[nodiscard]] bool is_install_path(std::string_view path);

// The install folder's name in `path` ("ULUS10566Data"), or empty when
// `path` is not the install's.
[[nodiscard]] std::string_view install_folder_of(std::string_view path);

// Whether D012_DATA_INSTALL's value (null when it is not set) asks for the
// game's own Data Install, as on a PSP: set, not empty, and not "0".
[[nodiscard]] bool offered(const char *value);

} // namespace d012::data_install_rules
