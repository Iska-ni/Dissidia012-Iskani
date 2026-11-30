// The Linux setup on the port's own screens, in the game's look
// (d012_linux_setup.hpp). The AppImage's AppRun (tools/port/linux_setup/AppRun)
// runs `D012Native --linux-setup` from the AppImage when there is a desktop:
//
//  1. Where to install: ~/Games/Dissidia012 unless the player chooses another
//     folder in the setup's file browser, or ~/Games/Dissidia012-linux when
//     that one holds the Windows version (a Proton install), another copy or
//     other files (folder_in). A folder with the Windows version in it
//     (D012Native.exe), the home folder itself and a folder that cannot be
//     written are refused.
//  2. The program copied there from the AppImage's payload/, with progress:
//     each file under a temporary name, then renamed over the previous one
//     (Linux renames over a running program, never writes into it). data/
//     (saves, settings, mods) and game-code/ are not in the payload and are
//     kept, so choosing the same folder again updates it. setup.ini gets the
//     version (the menu's Download and install looks for the file:
//     d012_update_install.cpp), and the menu entry is written, which the
//     player adds to Steam (D012_SETUP_NO_MENU=1: none).
//  3. The copy just installed starts, in a session of its own. Its first start
//     asks for the disc on PortableKit's setup screens (the disc image, then
//     copy it or use it where it is), compiles the game's code on them
//     (d012_game_code.cpp) and plays. After an update it finds the game set up
//     and compiles only when the new version needs it.
//
// With no window it ends with kNoWindow, and AppRun asks as text. AppRun gives
// it a data directory of its own (D012_DATA_DIR), so nothing is written into
// the AppImage; the copy it starts gets none of that and finds its own.
//
// MIT licence; see port/README.md.

#include "d012_linux_setup.hpp"

#if defined(__linux__) && !defined(PORTABLEKIT_ANDROID_APP) && defined(PORTABLEKIT_HAS_RENDERER)

#include "d012_version.hpp"

#include "app_paths.hpp"
#include "hle/hle_common.hpp"
#include "install/installer.hpp"
#include "install/user_data.hpp"
#include "system.hpp"
#include "ui/file_browser.hpp"
#include "ui/layer.hpp"
#include "ui/ui.hpp"
#include "ui/widgets.hpp"

#include <imgui.h>

#include <fcntl.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

extern char **environ;

namespace d012::linux_setup {
namespace {

namespace fs = std::filesystem;
namespace install = portablekit::install;
namespace ui = portablekit::ui;

constexpr const char *kAppName = "Dissidia 012 (PC port)";
constexpr const char *kSubtitle = "Setup";
constexpr const char *kMenuEntry = "dissidia012-pc.desktop";
constexpr const char *kCopying = "Copying the program";
constexpr const char *kCancelNote =
    "Cancelling stops the copy. Run the setup again to finish it; your saves, settings and mods stay.";
// Beside the program in an installed copy, never in the payload: left as they are.
constexpr const char *kKept[] = {"data", "game-code", "update-download", "update-old"};
// What this run was given or set for itself (AppRun's data directory and what
// d012_portable.cpp set from it, the AppImage's own variables, a test's
// scripted input): the copy it starts finds its own.
constexpr const char *kNotPassedOn[] = {"D012_DATA_DIR", "D012_MEMORY_STICK_DIR", "D012_OVERLAY_DIR",
                                        "APPIMAGE",      "APPDIR",                "ARGV0",
                                        "OWD",           "D012_INPUT_SCRIPT"};

std::string utf8(const fs::path &path) { return install::path_to_utf8(path); }

float font() { return ui::Layer::get().font_size(); }

fs::path home() { return ui::FileBrowser::home(); }

// The names the game's own folder is given, in order of preference (folder_in).
constexpr const char *kFolderNames[] = {"Dissidia012", "Dissidia012-linux", "Dissidia012-linux-2",
                                        "Dissidia012-linux-3"};

fs::path applications() {
    const char *xdg = std::getenv("XDG_DATA_HOME");
    const fs::path base = xdg != nullptr && *xdg == '/' ? fs::path(xdg) : home() / ".local" / "share";
    return base / "applications";
}

// Esc, or the pad's back button.
bool back_pressed() {
    ui::Layer &layer = ui::Layer::get();
    const ImGuiKey cancel = layer.confirm_south() ? ImGuiKey_GamepadFaceRight : ImGuiKey_GamepadFaceDown;
    const bool back = layer.take_back();
    return ImGui::IsKeyPressed(cancel, false) || back;
}

// Why `dir` cannot take the game, or nothing.
std::string problem_with(const fs::path &dir) {
    std::error_code ec;
    const std::string shown = utf8(dir);
    const std::string own_folder =
        "Choose a folder of its own for the game, such as " + utf8(home() / "Games" / kFolderNames[0]) + ".";
    if (shown.find('\n') != std::string::npos) return "Choose a folder without a line break in its name.";
    if (dir == dir.root_path() || fs::equivalent(dir, home(), ec)) return own_folder;
    if (fs::equivalent(dir, portablekit::executable_directory(), ec)) return "The setup runs from this folder. " + own_folder;
    if (fs::exists(dir / "D012Native.exe", ec))
        return shown + " holds the Windows version of the port (for Proton). Choose another folder for the Linux "
                       "version: the two cannot share one.";
    if (fs::exists(dir, ec) && !fs::is_directory(dir, ec)) return shown + " is a file, not a folder.";
    // The folder, or the nearest folder above it that exists, is where it is made.
    fs::path existing = dir;
    while (!fs::exists(existing, ec) && existing.has_parent_path() && existing.parent_path() != existing)
        existing = existing.parent_path();
    if (access(existing.c_str(), W_OK) != 0) return "Cannot write to " + shown + ".";
    return {};
}

bool installed_in(const fs::path &dir) {
    std::error_code ec;
    return fs::is_regular_file(dir / "D012Native", ec) && fs::is_regular_file(dir / "setup.ini", ec);
}

// A folder that does not exist yet, or one with nothing in it.
bool empty_or_missing(const fs::path &dir) {
    std::error_code ec;
    if (!fs::exists(dir, ec)) return true;
    return fs::is_directory(dir, ec) && fs::directory_iterator(dir, ec) == fs::directory_iterator() && !ec;
}

// The game's own folder inside `base`: the first of kFolderNames that is free
// (missing or empty) or holds a copy this setup installed, and that nothing
// else refuses. So ~/Games/Dissidia012 holding the Windows version (a Proton
// install), another copy or other files is passed over for
// ~/Games/Dissidia012-linux, and the file browser, which makes no folders, is
// not needed for it. With none free, the first name: the screen says why it
// cannot be used.
fs::path folder_in(const fs::path &base) {
    for (const char *name : kFolderNames) {
        const fs::path dir = base / name;
        if (problem_with(dir).empty() && (installed_in(dir) || empty_or_missing(dir))) return dir;
    }
    return base / kFolderNames[0];
}

fs::path default_folder() { return folder_in(home() / "Games"); }

// Where the game goes when the player chooses `chosen`: the folder itself when
// it is empty or holds a copy of the game already (its program, or data/ with a
// memory stick), else a folder of its own inside it (folder_in). The file
// browser makes no folders, so choosing ~/Games, say, puts the game in
// ~/Games/Dissidia012 rather than among whatever else is there.
fs::path install_folder_in(const fs::path &chosen) {
    std::error_code ec;
    if (installed_in(chosen) || fs::is_regular_file(chosen / "D012Native", ec) ||
        fs::is_directory(chosen / "data" / "ms0", ec))
        return chosen;
    if (fs::is_directory(chosen, ec) && empty_or_missing(chosen)) return chosen;
    return folder_in(chosen);
}

// Why folder_in passed over the first name for `dir`, or nothing.
std::string passed_over(const fs::path &dir) {
    std::error_code ec;
    if (dir.filename() == kFolderNames[0]) return {};
    const fs::path usual = dir.parent_path() / kFolderNames[0];
    if (!fs::exists(usual, ec)) return {};
    // The path is on the line above, so the usual folder by its name alone.
    const std::string name = std::string(kFolderNames[0]) + " next to it holds ";
    if (fs::exists(usual / "D012Native.exe", ec)) return name + "the Windows version of the port (for Proton).";
    if (fs::exists(usual / "D012Native", ec)) return name + "another copy of the game.";
    return name + "other files.";
}

enum class Answer { Install, ChooseFolder, Quit };

Answer ask_where(const fs::path &dir, const std::string &note) {
    ui::Layer &layer = ui::Layer::get();
    const std::string problem = problem_with(dir);
    const bool update = problem.empty() && installed_in(dir);
    std::optional<Answer> answer;
    bool first = true;
    layer.run(
        [&] {
            if (back_pressed()) {
                answer = Answer::Quit;
                return false;
            }
            ui::begin_panel("##linux-setup", std::string("Install ") + kAppName, kSubtitle, false);
            ui::begin_content();
            ImGui::Dummy({0.0f, font() * 0.3f});
            ui::paragraph(std::string("This sets up ") + kAppName + " " + d012::kVersion +
                          " from your own copy of the game: the .iso of your Dissidia 012 Duodecim Final Fantasy "
                          "disc, USA (ULUS10566) or Europe (ULES01505).");
            ImGui::Dummy({0.0f, font() * 0.4f});
            ui::paragraph("Once the program is copied, the game asks for the disc image, decrypts the game's program "
                          "and compiles the game's code on this computer, which takes several minutes. Nothing is "
                          "downloaded, and nothing made from your disc leaves this computer.",
                          ui::colors::kTextDim);
            ImGui::Dummy({0.0f, font() * 0.4f});
            ui::section("Install folder");
            ImGui::Indent(std::round(16.0f * layer.scale()));
            ui::paragraph(utf8(dir), ui::colors::kTextDim);
            if (problem.empty() && !note.empty()) ui::paragraph(note, ui::colors::kTextDim);
            if (!problem.empty())
                ui::paragraph(problem, ui::colors::kDanger);
            else if (update)
                ui::paragraph("A copy is installed here. Updating it keeps your saves, settings and mods.",
                              ui::colors::kGood);
            ImGui::Unindent(std::round(16.0f * layer.scale()));
            ImGui::Dummy({0.0f, font() * 0.6f});
            ui::RowOptions install_options;
            install_options.disabled = !problem.empty();
            install_options.description =
                update ? "Copies this version's program over the one there, then starts the game."
                       : "Copies the program into this folder, then starts it to set the game up from your disc.";
            if (first && problem.empty()) ui::focus_next_row();
            if (ui::button_row(update ? "Update here" : "Install here", install_options)) answer = Answer::Install;
            ui::RowOptions folder_options;
            folder_options.description = "Choose the install folder in the file browser.";
            if (first && !problem.empty()) ui::focus_next_row();
            if (ui::button_row("Choose another folder", folder_options)) answer = Answer::ChooseFolder;
            first = false;
            ImGui::Dummy({0.0f, font() * 0.6f});
            ui::paragraph("The game is added to the application menu under Games. To play it in Steam, right-click "
                          "it there and choose Add to Steam.",
                          ui::colors::kTextDim);
            ui::begin_footer();
            ui::hints({{ui::Control::Confirm, "Select"}, {ui::Control::Back, "Quit"}});
            ui::end_panel();
            return !answer;
        },
        false);
    return answer.value_or(Answer::Quit);
}

std::optional<fs::path> choose_folder(const fs::path &dir) {
    ui::Layer &layer = ui::Layer::get();
    std::error_code ec;
    fs::path start = dir;
    while (!fs::is_directory(start, ec) && start.has_parent_path() && start.parent_path() != start)
        start = start.parent_path();
    ui::FileBrowser::Options options;
    options.extensions = {};
    options.filter_name = "folders";
    options.listed_name = "folders";
    options.empty_note = "No folders here.";
    options.choose_folder = "Install in this folder";
    ui::FileBrowser browser(start, std::move(options));
    std::optional<fs::path> chosen;
    layer.run(
        [&] {
            const bool back = back_pressed();
            ui::begin_panel("##linux-setup-folder", "Choose the install folder", kSubtitle, false);
            ui::begin_content();
            const ui::FileBrowser::Result result = browser.frame(back);
            layer.set_description("Open a folder and choose Install in this folder. The game goes in it when it is "
                                  "empty or holds the game already, else in a folder of its own inside it.");
            ui::begin_footer();
            ui::hints({{ui::Control::Confirm, "Open"}, {ui::Control::Back, "Up a folder"}});
            ui::end_panel();
            if (result == ui::FileBrowser::Result::Chosen) chosen = browser.chosen();
            return result == ui::FileBrowser::Result::Browsing;
        },
        false);
    // "All files" lists files too: one chosen means its folder.
    if (chosen && !fs::is_directory(*chosen, ec)) chosen = chosen->parent_path();
    if (chosen) {
        *chosen = chosen->lexically_normal();
        if (!chosen->has_filename() && chosen->has_relative_path()) *chosen = chosen->parent_path();
    }
    return chosen;
}

// --- Installing ------------------------------------------------------------

[[noreturn]] void fail(const std::string &what, const fs::path &path, int error) {
    throw install::InstallError(what + " " + utf8(path) + ": " + std::strerror(error));
}

struct Fd {
    int fd = -1;
    ~Fd() {
        if (fd >= 0) ::close(fd);
    }
};

struct Item {
    fs::path from;
    fs::path to;
    fs::file_type type{};
    std::uintmax_t size{};
};

std::vector<Item> program_files(const fs::path &from, const fs::path &to, std::uintmax_t &total) {
    std::vector<Item> items;
    total = 0;
    for (auto it = fs::recursive_directory_iterator(from); it != fs::recursive_directory_iterator(); ++it) {
        const fs::path relative = it->path().lexically_relative(from);
        bool kept = false;
        for (const char *name : kKept) kept = kept || (it.depth() == 0 && relative == fs::path(name));
        if (kept) {
            it.disable_recursion_pending();
            continue;
        }
        Item item{it->path(), to / relative, it->symlink_status().type(), 0};
        if (item.type == fs::file_type::regular) {
            item.size = it->file_size();
            total += item.size;
        }
        items.push_back(std::move(item));
    }
    return items;
}

// A file under a temporary name, then renamed over the one there.
void copy_file(const Item &item, std::uintmax_t &done, std::uintmax_t total, install::InstallerUi &screens) {
    const fs::path part = item.to.string() + ".setup-part";
    Fd in{::open(item.from.c_str(), O_RDONLY | O_CLOEXEC)};
    if (in.fd < 0) fail("Cannot read", item.from, errno);
    struct stat status {};
    if (::fstat(in.fd, &status) != 0) fail("Cannot read", item.from, errno);
    Fd out{::open(part.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600)};
    if (out.fd < 0) fail("Cannot write", part, errno);
    try {
        std::vector<char> buffer(1u << 20);
        for (;;) {
            const ssize_t got = ::read(in.fd, buffer.data(), buffer.size());
            if (got < 0 && errno == EINTR) continue;
            if (got < 0) fail("Cannot read", item.from, errno);
            if (got == 0) break;
            for (ssize_t written = 0; written < got;) {
                const ssize_t n = ::write(out.fd, buffer.data() + written, static_cast<std::size_t>(got - written));
                if (n < 0 && errno == EINTR) continue;
                if (n < 0) fail("Cannot write", item.to, errno);
                written += n;
            }
            done += static_cast<std::uintmax_t>(got);
            screens.progress(kCopying, done, total);
        }
        if (::fchmod(out.fd, status.st_mode & 07777) != 0) fail("Cannot write", item.to, errno);
        const int fd = out.fd;
        out.fd = -1;
        if (::close(fd) != 0) fail("Cannot write", item.to, errno);
        if (::rename(part.c_str(), item.to.c_str()) != 0) fail("Cannot write", item.to, errno);
    } catch (...) {
        std::error_code ec;
        fs::remove(part, ec);
        throw;
    }
}

void copy_link(const Item &item) {
    const fs::path target = fs::read_symlink(item.from);
    std::error_code ec;
    if (fs::is_symlink(fs::symlink_status(item.to, ec)) || fs::is_regular_file(fs::symlink_status(item.to, ec)))
        fs::remove(item.to);
    fs::create_symlink(target, item.to);
}

template <typename Write>
void write_file(const fs::path &file, fs::perms perms, const Write &write) {
    const fs::path part = file.string() + ".setup-part";
    {
        std::ofstream out(part, std::ios::trunc);
        write(out);
        out.close();
        if (!out) fail("Cannot write", file, errno != 0 ? errno : EIO);
    }
    fs::permissions(part, perms);
    fs::rename(part, file);
}

// setup.ini beside the program: its version, the other lines kept.
void write_setup_ini(const fs::path &dir) {
    std::vector<std::string> lines;
    {
        std::ifstream in(dir / "setup.ini");
        for (std::string line; std::getline(in, line);)
            if (line.rfind("version=", 0) != 0) lines.push_back(line);
    }
    lines.push_back(std::string("version=") + d012::kVersion);
    write_file(dir / "setup.ini", fs::perms(0644), [&](std::ofstream &out) {
        for (const std::string &line : lines) out << line << '\n';
    });
}

// A desktop entry's string value: its escapes are backslashes.
std::string entry_string(const std::string &text) {
    std::string escaped;
    for (const char c : text) {
        if (c == '\\') escaped += '\\';
        escaped += c;
    }
    return escaped;
}

// The program as Exec's one argument: quoted, with the characters the format
// reserves inside quotes escaped, then as a string value.
std::string exec_argument(const std::string &program) {
    std::string quoted = "\"";
    for (const char c : program) {
        if (c == '"' || c == '`' || c == '$' || c == '\\') quoted += '\\';
        if (c == '%') quoted += '%';
        quoted += c;
    }
    quoted += '"';
    return entry_string(quoted);
}

std::string menu_entry(const fs::path &dir) {
    return std::string("[Desktop Entry]\n"
                       "Type=Application\n"
                       "Name=") +
           kAppName +
           "\n"
           "Comment=Dissidia 012 Duodecim Final Fantasy, from your own disc\n"
           "Exec=" +
           exec_argument(utf8(dir / "D012Native")) + "\nPath=" + entry_string(utf8(dir)) +
           "\nIcon=" + entry_string(utf8(dir / "dissidia012.png")) +
           "\n"
           "Terminal=false\n"
           "Categories=Game;\n";
}

// A program run with its output dropped, waited for; nothing when it is not there.
void run_quietly(const std::vector<std::string> &args) {
    std::vector<char *> argv;
    for (const std::string &arg : args) argv.push_back(const_cast<char *>(arg.c_str()));
    argv.push_back(nullptr);
    const pid_t pid = ::fork();
    if (pid == 0) {
        const int null = ::open("/dev/null", O_RDWR);
        if (null >= 0) {
            ::dup2(null, 0);
            ::dup2(null, 1);
            ::dup2(null, 2);
        }
        ::execvp(argv[0], argv.data());
        ::_exit(127);
    }
    if (pid > 0) {
        int status = 0;
        while (::waitpid(pid, &status, 0) < 0 && errno == EINTR) {
        }
    }
}

void write_menu_entry(const fs::path &dir) {
    const fs::path folder = applications();
    fs::create_directories(folder);
    const std::string text = menu_entry(dir);
    write_file(folder / kMenuEntry, fs::perms(0755), [&](std::ofstream &out) { out << text; });
    run_quietly({"update-desktop-database", folder.string()});
}

void install_program(const fs::path &dir, install::InstallerUi &screens) {
    try {
        const fs::path from = portablekit::executable_directory();
        fs::create_directories(dir);
        std::uintmax_t total = 0;
        std::uintmax_t done = 0;
        const std::vector<Item> items = program_files(from, dir, total);
        screens.progress(kCopying, 0, total);
        for (const Item &item : items) {
            switch (item.type) {
            case fs::file_type::directory: fs::create_directories(item.to); break;
            case fs::file_type::symlink: copy_link(item); break;
            case fs::file_type::regular: copy_file(item, done, total, screens); break;
            default: break;  // The payload has nothing else.
            }
        }
        fs::create_directories(dir / "data" / "mods");
        write_setup_ini(dir);
        const char *no_menu = std::getenv("D012_SETUP_NO_MENU");
        if (no_menu == nullptr || std::string(no_menu) != "1") write_menu_entry(dir);
    } catch (const fs::filesystem_error &e) {
        const std::string where = e.path1().empty() ? std::string() : ": " + utf8(e.path1());
        throw install::InstallError(e.code().message() + where);
    }
}

// close_range(2) (Linux 5.11), by number: the SDK's headers may not name it.
// Where the kernel has none, a loop marks the descriptors instead.
#if defined(SYS_close_range)
constexpr long kCloseRange = SYS_close_range;
#else
constexpr long kCloseRange = 436;
#endif
constexpr unsigned kCloseRangeCloexec = 1u << 2;

// Starts the copy in `dir` in a session of its own, with this run's own
// variables left out. False, with why, when it could not be started.
bool start_installed(const fs::path &dir, std::string &why) {
    const std::string program = (dir / "D012Native").string();
    const std::string folder = dir.string();
    std::vector<std::string> variables;
    for (char **entry = environ; entry != nullptr && *entry != nullptr; ++entry) {
        const std::string text = *entry;
        const std::string name = text.substr(0, text.find('='));
        bool drop = false;
        for (const char *dropped : kNotPassedOn) drop = drop || name == dropped;
        if (!drop) variables.push_back(text);
    }
    std::vector<char *> envp;
    for (std::string &variable : variables) envp.push_back(variable.data());
    envp.push_back(nullptr);
    char *const argv[] = {const_cast<char *>(program.c_str()), nullptr};
    // The child says through this pipe why exec failed; at exec it closes.
    int pipe_fds[2];
    if (::pipe2(pipe_fds, O_CLOEXEC) != 0) {
        why = std::strerror(errno);
        return false;
    }
    const pid_t pid = ::fork();
    if (pid == 0) {
        ::close(pipe_fds[0]);
        ::setsid();
        int error = 0;
        if (::chdir(folder.c_str()) != 0) error = errno;
        if (error == 0) {
            const int null = ::open("/dev/null", O_RDWR);
            if (null >= 0) {
                ::dup2(null, 0);
                ::dup2(null, 1);
                ::dup2(null, 2);
                if (null > 2) ::close(null);
            }
            // Nothing else of this run's goes along, above all its connection
            // to the display, which would keep the setup's window up while the
            // game runs: every other descriptor closes at exec.
            if (::syscall(kCloseRange, 3u, ~0u, kCloseRangeCloexec) != 0)
                for (int fd = 3; fd < 4096; ++fd) ::fcntl(fd, F_SETFD, FD_CLOEXEC);
            ::execve(program.c_str(), argv, envp.data());
            error = errno;
        }
        [[maybe_unused]] const ssize_t sent = ::write(pipe_fds[1], &error, sizeof(error));
        ::_exit(127);
    }
    ::close(pipe_fds[1]);
    if (pid < 0) {
        why = std::strerror(errno);
        ::close(pipe_fds[0]);
        return false;
    }
    int error = 0;
    ssize_t got = 0;
    do {
        got = ::read(pipe_fds[0], &error, sizeof(error));
    } while (got < 0 && errno == EINTR);
    ::close(pipe_fds[0]);
    if (got == static_cast<ssize_t>(sizeof(error))) {
        int status = 0;
        ::waitpid(pid, &status, 0);
        why = std::strerror(error);
        return false;
    }
    return true;
}

} // namespace

int main(int, char **) {
    if (portablekit::ensure_renderer() == nullptr || !ui::Layer::get().attached()) {
        std::cerr << "[linux-setup] no window to show the setup in" << std::endl;
        return kNoWindow;
    }
    // The renderer's present thread ends before this returns, as it does when
    // the game stops (PortableKit's main): at exit it would still present
    // while the statics it uses are torn down.
    struct StopPresenting {
        ~StopPresenting() { portablekit::stop_presenting(); }
    } stop_presenting;
    ui::Layer &layer = ui::Layer::get();
    layer.set_interactive(true);
    fs::path dir = default_folder();
    // Why the folder is not the usual one, when folder_in passed it over.
    std::string note = passed_over(dir);
    for (;;) {
        const Answer answer = ask_where(dir, note);
        if (layer.window_closed() || answer == Answer::Quit) return 0;
        if (answer == Answer::ChooseFolder) {
            if (const std::optional<fs::path> chosen = choose_folder(dir)) {
                dir = install_folder_in(*chosen);
                note = dir == *chosen ? std::string() : passed_over(dir);
            }
            if (layer.window_closed()) return 0;
            continue;
        }
        std::error_code ec;
        const fs::path target = fs::weakly_canonical(dir, ec);
        if (!ec) dir = target;
        const std::unique_ptr<install::InstallerUi> screens = ui::make_setup_screens();
        if (!screens) return kNoWindow;
        try {
            screens->run_task(
                "Installing the program", [&] { install_program(dir, *screens); }, kCancelNote);
        } catch (const install::InstallCancelled &) {
            std::cout << "[linux-setup] cancelled" << std::endl;
            if (layer.window_closed()) return 1;
            continue;
        } catch (const std::exception &e) {
            std::cerr << "[linux-setup] " << e.what() << std::endl;
            ui::show_problem("The game could not be installed",
                             "Installing in " + utf8(dir) + " did not succeed:\n\n" + e.what() +
                                 "\n\nRun the setup again to try again.",
                             false);
            return 1;
        }
        std::string why;
        if (!start_installed(dir, why)) {
            std::cerr << "[linux-setup] " << utf8(dir / "D012Native") << " did not start: " << why << std::endl;
            ui::show_problem("The game could not be started",
                             "The game is installed in " + utf8(dir) + ", but it did not start: " + why +
                                 ".\n\nStart it from the application menu, under Games.",
                             false);
            return 1;
        }
        std::cout << "[linux-setup] installed in " << utf8(dir) << "; the game starts" << std::endl;
        return 0;
    }
}

void refresh_menu_entry() {
    std::error_code ec;
    const fs::path entry = applications() / kMenuEntry;
    if (!fs::is_regular_file(entry, ec)) return;
    std::ifstream in(entry);
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    in.close();
    // Only this copy's entry: it names this folder.
    const fs::path dir = portablekit::executable_directory();
    if (text.find("\nPath=" + entry_string(utf8(dir)) + "\n") == std::string::npos) return;
    try {
        // Written again rather than touched: a desktop that watches the folder
        // sees a new file and reads it, with the icon that is there now.
        write_file(entry, fs::perms(0755), [&](std::ofstream &out) { out << text; });
        run_quietly({"update-desktop-database", applications().string()});
    } catch (const std::exception &e) {
        std::cerr << "[linux-setup] the menu entry was not refreshed: " << e.what() << std::endl;
    }
}

} // namespace d012::linux_setup

#elif defined(__linux__) && !defined(PORTABLEKIT_ANDROID_APP)

namespace d012::linux_setup {
int main(int, char **) { return kNoWindow; }
void refresh_menu_entry() {}
} // namespace d012::linux_setup

#endif
