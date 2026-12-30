// The suite's main on Android, where it runs inside an app on the device rather than in a shell on the build
// machine. Before the cases run it:
//   - sets each environment variable an "--env NAME=VALUE" argument names, and hands gtest the remaining
//     arguments, since the device has none of the build machine's environment;
//   - points HOME at the app's data directory, so the cases find the ROM where a run places it on the device,
//     at ci-assets/kirpich/tetris.gb under that directory, as they find it under a runner's own home;
//   - unpacks the files the cases read from the checkout, which ride in the APK's assets, into unpacked/ in the
//     app's data directory (KIRPICH_PROJECT_ROOT, tests/CMakeLists.txt): the directory is removed, the trees are
//     listed in the APK and copied file by file, so every run reads the files of the APK it installed.
// Built into the suite on Android only.

#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_system.h>

#include <gtest/gtest.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

// The app's data directory, its internal storage within it, and where the trees are unpacked beside it.
constexpr std::string_view kData     = "/data/data/com.kirpich.tests";
constexpr std::string_view kStorage  = "/data/data/com.kirpich.tests/files";
constexpr std::string_view kUnpacked = KIRPICH_PROJECT_ROOT;

// The trees the APK carries, at their paths relative to the repository root.
constexpr const char* kTrees[] = {"tests/fixtures", "src/vm", "app-icon/linux"};

struct Listing {
    std::string               dir;
    std::vector<std::string>* files;
    std::vector<std::string>* dirs;
};

SDL_EnumerationResult listEntry(void* userdata, const char* /*dirname*/, const char* name) {
    auto&             listing = *static_cast<Listing*>(userdata);
    const std::string path    = listing.dir + "/" + name;
    SDL_PathInfo      info{};
    if (!SDL_GetPathInfo(path.c_str(), &info)) {
        std::fprintf(stderr, "kirpich-tests: %s cannot be read in the APK: %s\n", path.c_str(), SDL_GetError());
        return SDL_ENUM_FAILURE;
    }
    (info.type == SDL_PATHTYPE_DIRECTORY ? listing.dirs : listing.files)->push_back(path);
    return SDL_ENUM_CONTINUE;
}

// Every file under `root` in the APK's assets, as a path relative to the assets' root.
bool listTree(const std::string& root, std::vector<std::string>& files) {
    std::vector<std::string> pending{root};
    while (!pending.empty()) {
        const std::string dir = pending.back();
        pending.pop_back();
        std::vector<std::string> dirs;
        Listing                  listing{.dir = dir, .files = &files, .dirs = &dirs};
        if (!SDL_EnumerateDirectory(dir.c_str(), listEntry, &listing)) {
            std::fprintf(stderr, "kirpich-tests: %s cannot be listed in the APK: %s\n", dir.c_str(), SDL_GetError());
            return false;
        }
        pending.insert(pending.end(), dirs.begin(), dirs.end());
    }
    return true;
}

bool unpackTrees() {
    namespace fs = std::filesystem;
    const fs::path  unpacked{std::string(kUnpacked)};
    std::error_code error;
    fs::remove_all(unpacked, error);
    if (error) {
        std::fprintf(stderr, "kirpich-tests: %s cannot be removed: %s\n", unpacked.c_str(), error.message().c_str());
        return false;
    }

    std::vector<std::string> files;
    for (const char* tree : kTrees) {
        if (!listTree(tree, files)) return false;
    }

    for (const std::string& file : files) {
        std::size_t size = 0;
        void*       data = SDL_LoadFile(file.c_str(), &size);
        if (data == nullptr) {
            std::fprintf(stderr, "kirpich-tests: %s cannot be read from the APK: %s\n", file.c_str(), SDL_GetError());
            return false;
        }
        const fs::path target = unpacked / file;
        fs::create_directories(target.parent_path(), error);
        std::ofstream out(target, std::ios::binary | std::ios::trunc);
        out.write(static_cast<const char*>(data), static_cast<std::streamsize>(size));
        SDL_free(data);
        if (error || !out) {
            std::fprintf(stderr, "kirpich-tests: %s cannot be written\n", target.c_str());
            return false;
        }
    }
    std::printf("kirpich-tests: unpacked %zu files into %s\n", files.size(), unpacked.c_str());
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    std::vector<char*> args;
    for (int i = 0; i < argc; ++i) {
        if (std::strcmp(argv[i], "--env") == 0 && i + 1 < argc) {
            const std::string assignment = argv[++i];
            const auto        equals     = assignment.find('=');
            if (equals == std::string::npos) {
                std::fprintf(stderr, "kirpich-tests: --env %s names no value (NAME=VALUE)\n", assignment.c_str());
                return 1;
            }
            setenv(assignment.substr(0, equals).c_str(), assignment.substr(equals + 1).c_str(), 1);
            continue;
        }
        args.push_back(argv[i]);
    }
    int count = static_cast<int>(args.size());
    args.push_back(nullptr);

    const char* storage = SDL_GetAndroidInternalStoragePath();
    if (storage == nullptr || std::string_view(storage) != kStorage) {
        std::fprintf(stderr, "kirpich-tests: the app's internal storage is %s, and the files are placed beside %s\n",
                     storage != nullptr ? storage : "(none)", std::string(kStorage).c_str());
        return 1;
    }
    setenv("HOME", std::string(kData).c_str(), 1);
    if (!unpackTrees()) return 1;

    ::testing::InitGoogleTest(&count, args.data());
    return RUN_ALL_TESTS();
}
