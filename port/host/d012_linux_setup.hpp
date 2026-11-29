// The Linux setup on the port's own screens (d012_linux_setup.cpp).
//
// MIT licence; see port/README.md.

#pragma once

namespace d012::linux_setup {

// `D012Native --linux-setup`, which the AppImage's AppRun runs from the
// AppImage when there is a desktop. Returns the program's exit code.
int main(int argc, char **argv);

// The exit code when there is no window to show the screens in: AppRun asks
// its questions as text then.
inline constexpr int kNoWindow = 3;

// After a start compiled the game's code: the menu entry the setup added for
// this copy is touched, so the desktop reads it again and shows the icon the
// compile wrote (dissidia012.png). Nothing when there is none.
void refresh_menu_entry();

} // namespace d012::linux_setup
