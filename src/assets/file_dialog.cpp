#include "assets/file_dialog.h"

#include <atomic>
#include <mutex>
#include <string_view>
#include <vector>

#include <SDL3/SDL_dialog.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_properties.h>

namespace kirpich::assets {

// One open's worth of what SDL reads until its callback fires - the filters' strings and the array that points at
// them, and the properties - and the answer the callback writes. SDL may call back on another thread, so the
// answer is written under `lock` and `finished` is the release/acquire handshake `poll` reads. The dialog and the
// callback each hold a reference, so whichever lets go last frees it.
struct FileDialog::Mailbox {
    std::vector<std::string>          names;
    std::vector<std::string>          patterns;
    std::vector<SDL_DialogFileFilter> filters;
    SDL_PropertiesID                  props = 0;

    std::mutex        lock;
    FileDialogAnswer  answer;
    std::atomic<bool> finished{false};

    Mailbox() = default;
    Mailbox(const Mailbox&)            = delete;
    Mailbox& operator=(const Mailbox&) = delete;
    ~Mailbox() {
        if (props != 0) {
            SDL_DestroyProperties(props);
        }
    }

    void finish(FileDialogAnswer ending) {
        {
            const std::lock_guard guard{lock};
            answer = std::move(ending);
        }
        finished.store(true, std::memory_order_release);
    }
};

namespace {

// SDL hands back UTF-8 on every platform; read as UTF-8, a path keeps its non-ASCII letters on Windows too.
std::filesystem::path pathFromUtf8(const char* utf8) {
    const std::string_view text{utf8};
    return std::filesystem::path{std::u8string_view{reinterpret_cast<const char8_t*>(text.data()), text.size()}};
}

std::string sdlError() {
    const char* why = SDL_GetError();
    return why != nullptr ? why : "";
}

// SDL's callback. `userdata` is the callback's own reference to the mailbox, let go of here.
void onDialogEnded(void* userdata, const char* const* filelist, int /*filter*/) {
    auto* const reference = static_cast<std::shared_ptr<FileDialog::Mailbox>*>(userdata);
    FileDialogAnswer answer;
    if (filelist == nullptr) {
        // The dialog itself failed; SDL_GetError is only meaningful here.
        answer.end   = FileDialogEnd::FAILED;
        answer.error = sdlError();
    } else if (filelist[0] == nullptr) {
        answer.end = FileDialogEnd::CANCELLED;
    } else {
        answer.end  = FileDialogEnd::CHOSEN;
        answer.path = pathFromUtf8(filelist[0]);
    }
    (*reference)->finish(std::move(answer));
    delete reference;
}

}  // namespace

bool FileDialog::openToRead(std::string_view title, std::span<const FileFilter> filters, SDL_Window* window) {
    return open(false, title, filters, window);
}

bool FileDialog::openToWrite(std::string_view title, std::span<const FileFilter> filters, SDL_Window* window) {
    return open(true, title, filters, window);
}

bool FileDialog::open(bool toWrite, std::string_view title, std::span<const FileFilter> filters,
                      SDL_Window* window) {
    if (busy()) {
        return false;
    }
    // A mailbox still held here has an answer nobody read, which goes with it.
    mailbox_ = std::make_shared<Mailbox>();

    // SDL refcounts subsystem initialization, so asking for video is safe whether or not it is up already. It is
    // never torn down here: on macOS the panel's completion handler is still unwinding when the callback returns,
    // and quitting the subsystem out from under it hangs the process.
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        mailbox_->finish({.end = FileDialogEnd::FAILED, .error = sdlError()});
        return true;
    }

    // The strings first, then the array that points into them, so no pointer is taken before its string has
    // stopped moving.
    for (const FileFilter& filter : filters) {
        mailbox_->names.push_back(filter.name);
        mailbox_->patterns.push_back(filter.pattern);
    }
    for (std::size_t i = 0; i < filters.size(); ++i) {
        mailbox_->filters.push_back({mailbox_->names[i].c_str(), mailbox_->patterns[i].c_str()});
    }

    // The properties form, because it is the one that takes a title: the dialog says what it is for. A platform
    // that cannot show a title shows its stock chrome, the same dialog without the words.
    const SDL_PropertiesID props = SDL_CreateProperties();
    mailbox_->props              = props;
    if (!mailbox_->filters.empty()) {
        SDL_SetPointerProperty(props, SDL_PROP_FILE_DIALOG_FILTERS_POINTER, mailbox_->filters.data());
        SDL_SetNumberProperty(props, SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER,
                              static_cast<Sint64>(mailbox_->filters.size()));
    }
    SDL_SetStringProperty(props, SDL_PROP_FILE_DIALOG_TITLE_STRING, std::string{title}.c_str());
    if (window != nullptr) {
        SDL_SetPointerProperty(props, SDL_PROP_FILE_DIALOG_WINDOW_POINTER, window);
    }

    auto* const reference = new std::shared_ptr<Mailbox>(mailbox_);
    SDL_ShowFileDialogWithProperties(toWrite ? SDL_FILEDIALOG_SAVEFILE : SDL_FILEDIALOG_OPENFILE, onDialogEnded,
                                     reference, props);
    return true;
}

bool FileDialog::busy() const noexcept {
    return mailbox_ != nullptr && !mailbox_->finished.load(std::memory_order_acquire);
}

std::optional<FileDialogAnswer> FileDialog::poll() {
    if (mailbox_ == nullptr || !mailbox_->finished.load(std::memory_order_acquire)) {
        return std::nullopt;
    }
    FileDialogAnswer answer;
    {
        const std::lock_guard guard{mailbox_->lock};
        answer = std::move(mailbox_->answer);
    }
    mailbox_.reset();
    return answer;
}

}  // namespace kirpich::assets
