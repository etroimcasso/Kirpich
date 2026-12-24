#pragma once

// The platform's native file dialog - Cocoa's, the XDG portal's over DBus, or the Windows shell's - asked for a
// file to read or a file to write, and answered later. SDL may deliver the answer on another thread and on a
// later tick, so the dialog is opened and then polled: the first-start ROM picker (first_start.h) polls it in a
// loop of its own, before there is a window, and the icon editor polls it once a tick from inside the engine's
// run loop, where the events are pumped already.
//
// One dialog at a time: opening while one is up does nothing and answers false. An answer nobody read is dropped by
// the next open, and a dialog destroyed while the platform's window is still up is safe - the answer arrives and is
// thrown away.
//
// SDL's dialog subsystem is built in by Kirpich's own CMakeLists.txt (SDL_DIALOG). A dialog is a platform window,
// so opening one starts SDL's video subsystem when it is not up yet, and leaves it up afterwards: the engine owns
// it from then on. Main thread only, as SDL requires.

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

struct SDL_Window;

namespace kirpich::assets {

// One entry of the dialog's file-type list: the name the dialog shows and the extensions it matches, in SDL's
// pattern form - `png`, `gb;gbc`, or `*` for every file.
struct FileFilter {
    std::string name;
    std::string pattern;
};

// How the dialog ended. SDL reports a failure and a cancellation through the same callback, told apart only by
// whether a file list came back; a player whose dialog broke is not told they declined.
enum class FileDialogEnd : std::uint8_t { CHOSEN, CANCELLED, FAILED };

struct FileDialogAnswer {
    FileDialogEnd         end = FileDialogEnd::CANCELLED;
    std::filesystem::path path;   // CHOSEN: the file
    std::string           error;  // FAILED: SDL's reason, or empty when it gave none
};

class FileDialog {
public:
    // Open the dialog for a file to read, or for a file to write. `title` is the dialog's, `filters` its file
    // types in the order it lists them, and `window` the window it belongs to, or null for a dialog with no window
    // over it. The platform's dialog proposes its own folder and, for a file to write, its own name. Answers
    // whether it opened one, which it does not while a dialog is up; a dialog SDL cannot show still counts as
    // opened, and answers FAILED on the next poll.
    bool openToRead(std::string_view title, std::span<const FileFilter> filters, SDL_Window* window);
    bool openToWrite(std::string_view title, std::span<const FileFilter> filters, SDL_Window* window);

    // Whether a dialog is up: opened, and not yet ended.
    [[nodiscard]] bool busy() const noexcept;

    // The answer, once, when the dialog has ended; nothing until then and nothing after.
    [[nodiscard]] std::optional<FileDialogAnswer> poll();

    // What one open shares with SDL's callback, which may outlive the dialog (file_dialog.cpp).
    struct Mailbox;

private:
    bool open(bool toWrite, std::string_view title, std::span<const FileFilter> filters, SDL_Window* window);

    std::shared_ptr<Mailbox> mailbox_;
};

}  // namespace kirpich::assets
