// The boot host: Tetris, on screen.
//
// The program that opens the window, draws and runs. It composes what the simulation layers hold — the
// state dispatcher and its handlers, the piece randomizer and the garbage fill on their shared machine,
// the hosted sound driver, the link cable — and adds the two things a picture needs: the tile art,
// uploaded once, and a per-frame bridge that turns the game's state into layers.
//
// The frame is two beats. simTick advances the machine's divider by one tick's worth of cycles and
// runs one game frame; renderLoop composes the screen that is up and submits it. The engine's run loop owns
// pacing at the true Game Boy rate, so the port sets no rate of its own.
//
// The cartridge's screens are two layers: the displayed map as tiles, and the object buffer as sprites
// over it. The port's own screens return their layers themselves (render/screens/). In two-player play
// the picture is wider (render/picture.h), and while the round is on screen a third layer draws the
// opponent's field beside the player's.
//
// The machine starts from the ported boot path (systems/boot.h), which is also what the four-button
// reset chord runs. What that path does NOT do is write the original's display, interrupt, stack and
// timer registers: this port draws through a display the engine owns and takes its frame from the
// engine's run loop, so those writes have nothing to reach. The one exception is the serial interrupt's
// enable, which the cable's own state carries (state/link_state.h). docs/contracts/boot.md §4 accounts for
// every line of the original's startup routine and what became of it.

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_keycode.h>
#include <SDL3/SDL_scancode.h>

#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/spdlog.h>

#include <retropp/app_identity.h>
#include <retropp/asset_registry.h>
#include <retropp/clock.h>
#include <retropp/draw_state.h>
#include <retropp/engine_config.h>
#include <retropp/input.h>
#include <retropp/renderer.h>
#include <retropp/run_loop.h>
#include <retropp/save_store.h>
#include <retropp/sdl_platform.h>
#include <retropp/user_files.h>
#include <retropp/version.h>
#include <retropp/viewport.h>
#include <retropp/vm.h>
#include <retropp/windowed_host.h>
#if defined(__linux__) && !defined(__ANDROID__)
#include <stdexcept>

#include <retropp/asset_policy.h>
#include <retropp/data_library.h>
#endif

#include <kirpich/action.h>
#include <kirpich/serial_role.h>

#include "assets/asset_root.h"
#include "assets/file_dialog.h"
#include "assets/first_start.h"
#include "assets/icon_file.h"
#include "assets/winner_pictures.h"
#if defined(__linux__) && !defined(__ANDROID__)
#include "assets/window_icon.h"
#endif
#include "render/background.h"
#include "render/components/back_button.h"
#include "render/components/forward_button.h"
#include "render/components/tile_layer.h"
#include "render/mouse_pause_field.h"
#include "render/display_fill.h"
#include "render/dmg_mode.h"
#include "render/face_pixels.h"
#include "render/ghost_piece.h"
#include "render/heart_indicator.h"
#include "render/top_score_name_arrows.h"
#include "render/icon_library.h"
#include "render/icon_sheet.h"
#include "render/opponent_field.h"
#include "render/picture.h"
#include "render/screens/achievements/notice.h"
#include "render/screens/link_notice/link_notice.h"
#include "render/screens/achievements/screen.h"
#include "render/screens/connect/connect.h"
#include "render/screens/connect/screen.h"
#include "render/screens/controls/screen.h"
#include "render/screens/display_settings/screen.h"
#include "render/screens/about/about.h"
#include "render/screens/about/screen.h"
#include "render/screens/dmg_screen/dmg_screen.h"
#include "render/screens/dmg_screen/screen.h"
#include "render/screens/first_launch/first_launch.h"
#include "render/screens/first_launch/screen.h"
#include "render/screens/get_ready/layout.h"
#include "render/screens/get_ready/screen.h"
#include "render/screens/icon_editor/icon_editor.h"
#include "render/screens/icon_editor/screen.h"
#include "render/screens/icon_library/icon_library.h"
#include "render/screens/icon_library/screen.h"
#include "render/screens/palette_editor/palette_editor.h"
#include "render/screens/palette_editor/screen.h"
#include "render/screens/palette_rotation/rotation_screen.h"
#include "render/screens/palette_rotation/screen.h"
#include "render/screens/profile/profile.h"
#include "render/screens/profile/screen.h"
#include "render/screens/room/room_screens.h"
#include "render/screens/room/screen.h"
#include "render/screens/room/spectate_screen.h"
#include "render/screens/rotation_editor/rotation_editor.h"
#include "render/screens/rotation_editor/screen.h"
#include "render/screens/palette_settings/screen.h"
#include "render/screens/carousel/screen.h"
#include "render/screens/list/screen.h"
#include "render/screens/mode_screen/screen.h"
#include "render/screens/settings/reset_confirm.h"
#include "render/screens/settings/screen.h"
#include "render/screens/stats_pages/screen.h"
#include "render/sprites.h"
#include "render/tile_atlas.h"
#include "render/two_player_names.h"
#include "render/two_player_pause.h"
#include "render/type_c_difficulty.h"
#include "state/achievement_persistence.h"
#include "state/controls.h"
#include "state/custom_icons.h"
#include "state/custom_palettes.h"
#include "state/high_score_persistence.h"
#include "state/custom_rotations.h"
#include "state/platform.h"  // kWindowIsTheScreen
#include "state/player_profile.h"
#include "state/settings.h"
#include "state/stats_persistence.h"
#include "systems/achievement_notice.h"
#include "systems/link_notice.h"
#include "systems/achievements.h"
#include "systems/achievements_screen.h"
#include "systems/boot.h"
#include "systems/controls.h"
#include "systems/controls_screen.h"
#include "systems/demo.h"
#include "systems/display_settings_screen.h"
#include "systems/enhancement_screens.h"
#include "systems/frame_palette.h"
#include "systems/game_context.h"
#include "systems/game_state_dispatcher.h"
#include "systems/gameplay.h"
#include "systems/high_scores.h"
#include "systems/input.h"
#include "systems/touch_controls.h"
#include "systems/launch_scenes.h"
#include "systems/line_clear.h"
#include "systems/link_discovery.h"
#include "systems/link_transport.h"
#include "systems/menu_screens.h"
#include "systems/palette_settings_screen.h"
#include "systems/picture.h"
#include "systems/profile_figures.h"
#include "systems/readouts.h"
#include "systems/rising_floor.h"
#include "systems/scoring.h"
#include "systems/serial_link.h"
#include "systems/settings_screen.h"
#include "systems/sound.h"
#include "systems/spectate.h"
#include "systems/stats.h"
#include "systems/stats_screens.h"
#include "systems/text_input.h"
#include "systems/title_screens.h"
#include "systems/two_player_names.h"
#include "systems/two_player_round.h"
#include "systems/two_player_setup.h"
#include "systems/two_player_victory.h"
#include "systems/type_b_ending.h"
#include "vm/garbage_fill.h"
#include "vm/piece_random.h"

namespace {

// The Game Boy's picture: the one the game opens in, and the one the tile bridge's 20x18 window
// assumes. Two-player play changes it to the wider one, through applySettings.
constexpr retropp::ViewportResolution kViewport = retropp::ViewportResolution::GameBoy;

// Where LoadFromPath assets resolve from.
//
// A player's assets are their own files: extracted from their cartridge, belonging to them, and they
// live in the player's directory beside their save — the same place UserFiles and SaveStore resolve.
// That is where the extractor writes and where the loaders read. Normally it is the per-user data
// directory, the same wherever the binary sits; with a portable.txt beside the application it is the
// Kirpich_data folder beside it, because the engine's default placement honors the file.
//
// A development build reads its project tree instead, so a developer who has run
// scripts/setup-dev-assets exercises the shipped load path against the files in their checkout.
// That only applies to a binary still inside that tree: developmentAssetRoot decides, and
// assets/asset_root.h explains why a binary that has been moved must not keep it.
void configureAssetRoot() {
#ifdef KIRPICH_PROJECT_ROOT
    // assetRoot() is the engine's default at this point: an absolute path to the executable's
    // directory, resolved by EngineConfig::setActive. Both sides are canonicalized so that symlinks
    // and `..` cannot make an inside path look like an outside one.
    std::error_code ec;
    const std::filesystem::path here = std::filesystem::weakly_canonical(retropp::assetRoot(), ec);
    const std::filesystem::path root =
        std::filesystem::weakly_canonical(std::filesystem::path{KIRPICH_PROJECT_ROOT}, ec);
    if (!ec) {
        if (const auto devRoot = kirpich::assets::developmentAssetRoot(here, root)) {
            retropp::setAssetRoot(*devRoot);
            return;
        }
    }
#endif

    // The player's directory. Resolving it creates it, so it is writable by the time the extractor
    // needs it. It can still fail — an identity the engine never published, or a platform that cannot
    // answer — and that is logged rather than aborted on, leaving the engine's own default: the
    // program's own directory. A portable folder that cannot be created never reaches here: the
    // engine shows the player an error box and ends the run at the first resolution.
    try {
        retropp::setAssetRoot(retropp::UserFiles{}.root());
    } catch (const retropp::SaveStoreError& error) {
        spdlog::error(
            "Could not resolve the data directory ({}). Falling back to the program's own "
            "directory, which works but is not where your files belong.",
            error.what());
    }
}

// What the window itself reports about being fullscreen.
//
// A player can leave fullscreen without going through the game — macOS lets a fullscreen window be
// dragged out of its Space, and every desktop has some equivalent. `Platform::fullscreen()` is the
// surface that should answer this, and it is where the answer belongs; it currently reports what the
// game last set rather than what the window is, so the game listens for SDL's own report instead.
//
// INTERIM, and only until the engine observes the change itself, which has been asked for upstream.
// When it lands, this watch and the reconciliation in the frame both come out, and the setting reads
// `platform.window().fullscreen()` instead.
struct FullscreenWatch {
    bool observed = false;  // what the window last reported
    bool changed  = false;  // set when a report has not been acted on yet
};

// Called by SDL as it pumps, on the pumping thread — the same thread the frame runs on, so the flags
// need no synchronization. It records and returns; acting on the change is the frame's business.
bool watchFullscreen(void* user, SDL_Event* event) {
    auto& watch = *static_cast<FullscreenWatch*>(user);
    if (event->type == SDL_EVENT_WINDOW_ENTER_FULLSCREEN) {
        watch.observed = true;
        watch.changed  = true;
    } else if (event->type == SDL_EVENT_WINDOW_LEAVE_FULLSCREEN) {
        watch.observed = false;
        watch.changed  = true;
    }
    return true;  // a watch observes; it never filters the event out
}

// Where the game's own log goes.
//
// A shipped build has no terminal to write into. It is launched from the Finder or from a desktop,
// and on Windows it is a windows-subsystem program with no console at all — so anything written to
// the console is either invisible or noise in a session that did not ask for it. The log goes beside
// the player's save instead, replaced each launch rather than grown forever, which keeps a
// first-start failure diagnosable when there is no developer at the machine.
//
// A Debug build keeps the console, where somebody is already looking.
void configureLogging([[maybe_unused]] const retropp::AppIdentity& identity) {
#ifdef NDEBUG
    try {
        const std::filesystem::path logFile = retropp::userDataDir(identity) / "kirpich.log";
        spdlog::set_default_logger(spdlog::basic_logger_mt("kirpich", logFile.string(), true));
        spdlog::flush_on(spdlog::level::info);
    } catch (const std::exception&) {
        // An unresolvable or unwritable directory is not worth ending a run over. The console logger
        // stays; on a windowed launch nothing reads it, which is the same place we started.
    }
#endif
}

}  // namespace

int main(int /*argc*/, char* /*argv*/[]) {
    const retropp::AppIdentity identity{.organization = std::string{kirpich::kSaveOrganization},
                                        .application  = std::string{kirpich::kSaveApplication}};

    configureLogging(identity);
    spdlog::info("Kirpich {} — Polyrhythm engine {}", KIRPICH_VERSION, retropp::version());

    // The player's own store, and the display choices they last made — read first, so the window can
    // be opened the way they left it rather than at the engine's default and then jumping to it. The
    // store is rooted at the directory the identity resolves to, which is the same directory a
    // default-constructed store finds once the config is published; naming it here is what lets the
    // config below be built complete and published once.
    retropp::SaveStore saves = retropp::SaveStore::atPath(retropp::userDataDir(identity));
    // Asked before anything is written: a store with neither the settings nor the statistics in it has never
    // seen a run, and the player is asked how they prefer their game before the copyright screen.
    const bool firstLaunch = kirpich::systems::isFirstLaunch(saves);
    kirpich::Settings  settings;
    kirpich::loadSettings(saves, settings);
    kirpich::Controls controls = kirpich::kDefaultControls;
    kirpich::loadControls(saves, controls);
    // The player's own palettes: the one being edited, which the game draws through while a custom
    // palette is in use, and the ninety-nine slots they can save it into.
    kirpich::CustomPalettes palettes;
    kirpich::loadCustomPalettes(saves, palettes);
    // The player's own rotations: the working rotation a round wears while its palette follows the
    // level in custom mode, and the ninety-nine slots they can save it into. The shipped presets are
    // compiled in and need no loading.
    kirpich::CustomRotations rotations;
    kirpich::loadCustomRotations(saves, rotations);
    // The player's own profile: the name they go by and the icon they draw.
    kirpich::PlayerProfile profile;
    kirpich::loadProfile(saves, profile);

    // The icons the player has kept from the icon editor, which the icon library offers under `custom`. Like the
    // profile, they outlive the dispatcher, whose two icon screens read and change them, and the loop.
    kirpich::CustomIcons customIcons;
    kirpich::loadCustomIcons(saves, customIcons);

    // How the picture fills the screen at launch, so the first frame is drawn the way the settings ask.
    const kirpich::render::DisplayFill startupFill = kirpich::render::displayFillFor(settings);

    // Where the window is the screen (Android), the system bars are its chrome: they are hidden from the first
    // frame, and the screen follows the device as it turns. On the desktop the window keeps its own chrome.
    // The canvas is the whole screen, with the picture centered on a wide one and at the top of a tall one, so
    // the Game Boy's buttons, where they are on the screen, sit in the room beside or below it. Everything the
    // game draws stays in the picture and is cut at its edge, and the room holds the buttons alone, black
    // where there are none - so a frame with no buttons in it is the picture with bars around it.
    const retropp::EngineConfig config{
        .identity     = identity,
        .window       = {.title                      = "Kirpich",
                         .suppressNativeWindowChrome = kirpich::kWindowIsTheScreen,
                         .orientations               = retropp::Orientations::Any},
        .viewport     = kViewport,
        .timing       = retropp::TimingProfile::GameBoy,
        .enhancements = {.windowScale = settings.windowScale,
                         .fullscreen  = settings.fullscreen,
                         .scale       = startupFill.scale,
                         .pixelAspect = startupFill.aspect,
                         .canvas           = retropp::Canvas::Output,
                         .picturePlacement = retropp::PicturePlacement::Auto},
        // The grid the renderer evaluates on: the output grid while the DMG look draws its dot grid
        // or its texture, the viewport grid otherwise (src/render/dmg_mode.h).
        .evaluationGrid = kirpich::render::evaluationGridFor(settings),
    };
    retropp::EngineConfig::setActive(config);

    configureAssetRoot();

    // The graphics come out of the player's own cartridge, so a first launch has none. Ask for the
    // ROM and read them out of it before anything that would try to load one exists — a refusal ends
    // the run here, with nothing built.
    const bool ready = kirpich::assets::ensureAssetsPresent(
        [](const std::string& text) { spdlog::warn("{}", text); });
    if (!ready) {
        return EXIT_FAILURE;
    }
    // The shoulders, the raised hand and the raised arm the big winner wears under a player's own icon are made
    // from those graphics, now if any is missing. Nothing waits on them.
    kirpich::assets::ensureWinnerPicturesPresent();

    retropp::SteadyClock clock;
    retropp::SdlPlatform platform;
    retropp::Renderer    renderer{platform.device(), platform.sdlWindow()};
    retropp::RunLoop     loop{clock};

#if defined(__linux__) && !defined(__ANDROID__)
    // On Linux an executable carries no icon, so the window is given the game's (assets/window_icon.h); macOS shows
    // the bundle's and Windows the executable's. The picture is baked into the binary, scanned on Linux alone
    // (src/CMakeLists.txt), and a window left without it only logs why.
    {
        retropp::DataLibrary& data = retropp::DataLibrary::instance();
        const retropp::DataId icon =
            data.registerData("app-icon/linux/kirpich-window-icon.png", retropp::AssetPolicy::Embed);
        try {
            kirpich::assets::setWindowIcon(platform.sdlWindow(), data.data(icon));
        } catch (const std::runtime_error& error) {
            spdlog::warn("The window icon could not be read, so the window has none: {}", error.what());
        }
    }
#endif

    // The icon editor's file dialog, over the game's window, and what the last one opened was asked for, kept for
    // its answer. Both outlive the dispatcher, whose editor polls the dialog a tick at a time while it is up.
    kirpich::assets::FileDialog                     iconFileDialog;
    std::optional<kirpich::systems::IconFileRequest> iconFileRequest;

    // The clock the statistics time a round against. The engine's is monotonic, so it never runs
    // backwards, and reading it costs nothing on the hot path because nothing reads it per frame -
    // only a round's start and end, a pause and an unpause, and the close-out below.
    const auto nowNanos = [&clock] {
        return static_cast<std::uint64_t>(clock.now().count());
    };

    // The calendar date an achievement is stamped with. The engine's clock is monotonic and cannot
    // report a date, so the port reads the system clock here - injected, like nowNanos, rather than
    // called inline, so an unlock date is pinned by a test like everything else. Read only at an
    // unlock, never per frame.
    //
    // The date is the player's own, not UTC: the system clock counts from an epoch and carries no
    // zone, so it is converted through the machine's local time. Taking the UTC day directly would
    // stamp an evening's play with tomorrow's date anywhere west of Greenwich. The conversion goes
    // through the C library rather than a time zone from <chrono>, whose database is not dependably
    // present across the platforms this builds on; the reentrant form spells differently on Windows.
    const auto nowDate = [] {
        const std::time_t now = std::chrono::system_clock::to_time_t(
            std::chrono::system_clock::now());

        std::tm local{};
#ifdef _WIN32
        localtime_s(&local, &now);
#else
        localtime_r(&now, &local);
#endif

        return kirpich::AchievementDate{
            .year  = static_cast<std::uint16_t>(local.tm_year + 1900),
            .month = static_cast<std::uint8_t>(local.tm_mon + 1),
            .day   = static_cast<std::uint8_t>(local.tm_mday)};
    };

    // How a finished round leaves, at every point one truly ends. The game-over screen and the rocket
    // scene both hand it this same closure: the round-end check runs, and then anything it awarded is
    // announced before the player reaches the screen the round was headed for. The reset and quit
    // paths below call the check on the game directly, since neither has a player to announce anything
    // to. The check does nothing unless a round has concluded, so a firing point reached without one
    // passes the destination straight through.
    const auto roundExit = [nowDate](kirpich::systems::GameContext& g, kirpich::GameState destination) {
        kirpich::systems::evaluateRoundEnd(g, nowDate);
        return kirpich::systems::achievementNoticeExit(g, destination);
    };

    // ── The machine ──────────────────────────────────────────────────────────
    // ONE virtual machine, shared. The piece randomizer and the garbage fill both read the divider,
    // and a Type B round init draws its pieces and then fills its garbage in the same frame — so the
    // draws advance the divider the fill goes on to read. Registering both routines on one machine
    // reproduces that coupling; a machine each would give each its own divider and throw it away.
    // Nothing in the types enforces this, which is why it is said here as well as at both headers.
    retropp::Vm  vm{retropp::VMPlatform::GameBoy, retropp::TimingProfile::GameBoy};
    const auto   drawPiece = kirpich::vm::registerPieceRandom(vm);
    const auto   garbageFold = kirpich::vm::registerGarbageFold(vm);

    // The rising floor draws its arriving rows from that same fold, so a Type C round's rises are part
    // of the same divider's history as its piece draws.
    const auto   riseFloor = kirpich::systems::makeRiseFloorHook(garbageFold);

    // ── The art ──────────────────────────────────────────────────────────────
    // Mutable for one reason: the custom palette set's colors change in place when the working
    // palette does. Given the working palette here, whether or not it is in use, so the set equals it
    // from the first frame and stepping onto it later shows what the player left.
    kirpich::render::TileAtlas tiles = kirpich::render::uploadTileAtlas(renderer);
    kirpich::render::updateCustomPalette(renderer, tiles, palettes.working);

    // The player's own icon as a sheet, kept equal to the one in their profile: uploaded here when they have
    // one of their own, and again whenever the icon editor or the icon library saves one.
    kirpich::render::IconSheet ownIcon;
    if (profile.iconEdited) {
        kirpich::render::uploadIcon(renderer, ownIcon, profile.icon);
    }

    // The other player's, uploaded when their profile arrives with an icon of their own. It is read only through a
    // profile that has one (LinkState::opponentProfile), so it is left in place when they go.
    kirpich::render::IconSheet opponentIcon;

    // The icon of each seat of the room this copy is in, by seat, uploaded when the room names a seat whose
    // player has one of their own (RoomState::iconsPending). A seat's sheet is read only while its player has
    // an icon of their own, so a sheet left from an earlier player is never drawn.
    std::array<kirpich::render::IconSheet, kirpich::systems::kRoomPlayersHigh> roomIcons{};

    // The icons a player can take without drawing one, read from their own extracted art. It outlives the
    // dispatcher, whose icon library handler reads the icons, and the loop that draws them.
    const kirpich::render::IconLibrary library = kirpich::render::loadIconLibrary(renderer);

    // A sheet for each icon the player has kept, in the same order, kept in step with them on every change.
    std::vector<kirpich::render::IconSheet> customSheets;
    kirpich::render::syncCustomIconSheets(renderer, customSheets, customIcons);

    // The DMG look, when the player has asked for it: one post-process stage over the composited frame,
    // registered once. Which of its parts the frame carries is read from the settings at each submission
    // (dmgModeEffect), the way the ghost piece is - the effect is content the frame declares, not state
    // the renderer keeps - and the grid it needs is set when the settings change (applySettings).
    const retropp::PostProcessStageId dmgStage = kirpich::render::registerDmgModeStage(renderer);

    // ── The game ─────────────────────────────────────────────────────────────
    kirpich::systems::GameContext game;


    // Which picture is up: the Game Boy's, or the wider one of two-player play (systems/picture.h). It
    // decides the viewport, the window's size and the fill. The end of the tick keeps it current.
    kirpich::systems::Picture appliedPicture = kirpich::systems::Picture::GAME_BOY;

    // The renderer's viewport and the window around it. Fullscreen is asked for either way, so leaving
    // it turns the window back on; the size is applied only when windowed, where it is the only thing
    // that can be seen. The engine ignores a setter handed the value it already has, so this is also
    // what the startup config above did and repeating it costs nothing. Set from the tick, the viewport
    // and the window's size go into force together, with the next tick's frame.
    const auto applyWindow = [&platform, &renderer,
                              &appliedPicture](const kirpich::Settings& current) {
        renderer.viewport(kirpich::render::viewportFor(appliedPicture));
        retropp::Window& window = platform.window();
        window.fullscreen(current.fullscreen);
        if (!current.fullscreen) {
            // The window holds its picture exactly - 160 x 144 or, wide or in two-player play,
            // 256 x 144, times the player's size - stepped down to the largest size that fits the
            // display.
            const retropp::PixelSize picture =
                kirpich::render::windowPictureFor(current, appliedPicture);
            const int scale = retropp::fitWindowScale(picture, platform.usableDisplaySize(),
                                                      current.windowScale);
            window.size(retropp::PixelSize{picture.width * scale, picture.height * scale});
        }
    };

    // How the picture fills the window: a window at whole multiples, fullscreen at the player's scaling
    // and aspect (src/render/display_fill.h). In force from the next frame drawn.
    const auto applyFill = [&renderer, &appliedPicture](const kirpich::Settings& current) {
        const kirpich::render::DisplayFill fill =
            kirpich::render::displayFillFor(current, appliedPicture);
        renderer.scaleMode(fill.scale);
        renderer.pixelAspect(fill.aspect);
    };

    // Put the display choices into effect: the window, the fill, and the grid the renderer evaluates on,
    // which is the output grid while the DMG look draws its dot grid or its texture and the viewport grid
    // otherwise (src/render/dmg_mode.h).
    const auto applySettings = [&renderer, applyWindow, applyFill](const kirpich::Settings& current) {
        applyWindow(current);
        applyFill(current);
        renderer.evaluationGrid(kirpich::render::evaluationGridFor(current));
    };

    // Once at launch: the engine config opens the window at square multiples, and a wide window is
    // wider than that. For a square window this repeats what the config already did.
    applySettings(settings);

    kirpich::systems::GameStateDispatcher dispatcher;

    // The link cable: the engine's link, carrying the two-player protocol's bytes to the other copy.
    // The connect screens open it - listening as the host, or dialing as the joiner - and pair the two
    // copies before anything else crosses. It outlives the game state, so a soft reset leaves two
    // linked copies linked at their title screens. When the other copy leaves, it closes an abandoned
    // round against the same clock every round is timed by. Each copy tells the other who its player is as
    // the two pair, with the figures as the records hold them then - the one-player ones as zeros while the
    // player hides them.
    kirpich::systems::LinkTransport transport{
        kirpich::systems::LinkNoticeWiring{.now = nowNanos}, [&profile, &game, &settings] {
            return kirpich::linkedProfile(profile, kirpich::systems::profileFigures(game.stats, game.achievements),
                                          !settings.hideSinglePlayerStats);
        }};

    // The room this copy hosts, while it hosts one: the transport seats its joiners in it (serveRoom).
    kirpich::systems::Room room;

    // The datagram sockets a waiting host announces itself from and a searching joiner hears it on.
    kirpich::systems::LinkDiscovery discovery;

    // Close what is being played: a round in progress is ended rather than leaking its time into
    // whatever the player does next, and a two-player match in progress is abandoned. A round that had
    // concluded but not yet been checked for achievements (left from the game-over screen before
    // pressing on) is checked while its state is still there; mid-round there is nothing pending. The
    // reset, the quit to the title screen and the end of the run each come through here first.
    const auto closePlay = [&game, nowNanos, nowDate] {
        kirpich::systems::endRound(game, nowNanos());
        kirpich::systems::recordMatchAbandoned(game);
        kirpich::systems::evaluateRoundEnd(game, nowDate);
    };

    // The reset the four-button chord asks for. Both places that detect the chord fire this same
    // closure, because the original reaches one routine from both of its detection sites.
    //
    // The dispatcher's own reset goes with it: the original's startup clears the held-buttons byte, so
    // the frame after a reset derives its presses against nothing and every button still down reads as
    // freshly pressed. That is also what makes a chord held down keep resetting until it is released.
    //
    // A reset parts two copies, whatever screen it comes from: the link is hung up, so the other copy
    // sees the connection fall and shows its notice, and two-player Start on either leads to the
    // connection menu again. A search, a listener and a dial go with it.
    const auto reset = [&game, &dispatcher, &transport, &discovery, closePlay] {
        discovery.stop();
        transport.hangUp(game);
        // The statistics themselves survive the reset, as the top scores do.
        closePlay();
        kirpich::systems::softReset(game);
        dispatcher.reset();
    };
    dispatcher.softReset = reset;

    // Left alone, the title screen counts down and plays one of the two recorded demos.
    //
    // Its bottom row holds a second item once the player has asked for the statistics. Asked per
    // frame, so switching them off in the settings screen and coming back leaves the title screen
    // the one item the cartridge's own layout has room for.
    //
    // Two-player Start asks whether the player has set a username, and shows the notice that one is
    // required while they have not.
    kirpich::systems::installTitleScreenHandlers(dispatcher, kirpich::systems::startDemo,
                                                 [&settings] { return settings.showStats; },
                                                 [&profile] { return profile.name.has_value(); });

    // Each difficulty screen refreshes its own game type's table on the way in and on every move,
    // which is also where a just-finished round's score is compared against it and inserted.
    //
    // The game-type box grows its second row of choices only while the player has the extra modes
    // turned on. Asked per frame, so turning them off in the settings screen and coming back leaves
    // the box the cartridge's again.
    kirpich::systems::installMenuScreenHandlers(dispatcher,
                                                kirpich::systems::updateTypeATopScores,
                                                kirpich::systems::updateTypeBTopScores,
                                                /*showSection=*/{},
                                                [&settings] { return settings.newModes; },
                                                kirpich::systems::updateTypeCTopScores);

    // Fold the session's time so far into the stored total and write the statistics out. Called
    // wherever the game already reaches the disk, so a crash costs the play since the last of those
    // points rather than the whole session.
    const auto persistStats = [&game, &saves, nowNanos] {
        kirpich::systems::bankApplicationTime(game, nowNanos());
        kirpich::saveStats(game.stats, saves);
        kirpich::saveStatsHeart(game.stats, saves);
        kirpich::saveStatsTwoPlayer(game.stats, saves);
        // The unlocked achievements go down beside the statistics: a round that just earned one is
        // recorded at the same points a round's statistics are.
        kirpich::saveAchievements(game.achievements, saves);
    };

    // A submitted name is the point the table is worth keeping, so that is where it is written back.
    // A round has just finished, so the statistics go down with it. The name entry reads the settings
    // for whether its letter wheel carries the digits (Settings::nameDigits).
    kirpich::systems::installHighScoreHandlers(
        dispatcher,
        [&saves, persistStats](const kirpich::HighScoreState& scores) {
            kirpich::saveTopScores(scores, saves);
            kirpich::saveTopScoresHeart(scores, saves);
            persistStats();
        },
        &settings);

    // The settings screen, reached from the title screen's third item and from a paused round. It
    // edits the same value the window was opened from, and writes every change out as it is made.
    const kirpich::systems::SettingsWiring settingsWiring{
        .settings = &settings,
        .apply    = applySettings,
        .save     = [&saves](const kirpich::Settings& current) {
            kirpich::saveSettings(current, saves);
        },
        .saveScores =
            [&saves](const kirpich::HighScoreState& scores) {
                kirpich::saveTopScores(scores, saves);
                kirpich::saveTopScoresHeart(scores, saves);
            },
        // The other two reset rows, each writing only its own documents. These do not bank the
        // application clock the way the round-end save does: the row has just cleared the total it
        // would bank into.
        .saveStats =
            [&saves](const kirpich::StatsState& stats) {
                kirpich::saveStats(stats, saves);
                kirpich::saveStatsHeart(stats, saves);
                kirpich::saveStatsTwoPlayer(stats, saves);
            },
        .saveAchievements =
            [&saves](const kirpich::AchievementState& earned) {
                kirpich::saveAchievements(earned, saves);
            },
        // Quitting a paused round to the title screen. A two-player round closes the link with it, so
        // the other copy reads this one as having left and both start again from the connection menu.
        // A one-player round leaves a link between two copies alone.
        .leaveRound =
            [&game, &transport, closePlay] {
                if (game.multiplayer.isMultiplayer) {
                    transport.reopen();
                }
                closePlay();
            },
        // Submitted rather than performed: the engine ends the run at the next frame boundary, so
        // the frame the player answered on finishes drawing first.
        .exit = [&loop] { loop.exitRequest(); },
        // Where the window is the screen the Controls row waits for a controller (controlsRowLocked).
        .padConnected = [&platform] { return !platform.connectedGamepads().empty(); },
    };
    kirpich::systems::installSettingsHandlers(dispatcher, settingsWiring);

    // The question a first launch asks before the copyright screen. The preset it applies is put into effect
    // and written out through the same wiring as every settings change.
    kirpich::systems::installFirstLaunch(dispatcher, settingsWiring);

    // The screens the first settings page opens: the window's two settings, and the palette. They
    // edit the same settings through the same wiring, so a change made on either is applied and
    // written out exactly as one made anywhere else. The Palette screen also reaches the player's
    // custom palettes: stepping onto a saved slot puts it into use, which is a change to the atlas's
    // custom set and a write of the palettes document.
    //
    // The palette editor, opened by the Palette screen's Down, edits the same custom palettes through
    // the same wiring: every change to the working palette is put on the atlas and written out. The
    // DMG screen, opened by the Display screen's Down, switches the look through the same wiring.
    kirpich::systems::installDisplaySettingsScreen(dispatcher, settingsWiring);
    kirpich::systems::installDmgScreen(dispatcher, settingsWiring);
    kirpich::systems::installAboutScreen(dispatcher, settingsWiring);
    const kirpich::systems::CustomPaletteWiring paletteWiring{
        .palettes = &palettes,
        .apply =
            [&renderer, &tiles](const kirpich::render::ShadeRamp& shades) {
                kirpich::render::updateCustomPalette(renderer, tiles, shades);
            },
        .save = [&saves](const kirpich::CustomPalettes& current) {
            kirpich::saveCustomPalettes(current, saves);
        },
    };
    kirpich::systems::installPaletteSettingsScreen(dispatcher, settingsWiring, paletteWiring);
    kirpich::systems::installPaletteEditor(dispatcher, settingsWiring, paletteWiring);

    // The rotation screen, opened by the Palette screen's Up, chooses which rotation a round's palette
    // follows. Stepping onto a saved rotation copies it into the working one and writes the rotations
    // document. Its held preview draws through the rotation set the reconcile in the tick keeps.
    const kirpich::systems::RotationWiring rotationWiring{
        .rotations = &rotations,
        .save = [&saves](const kirpich::CustomRotations& current) {
            kirpich::saveCustomRotations(current, saves);
        },
    };
    kirpich::systems::installRotationScreen(dispatcher, settingsWiring, rotationWiring);

    // The rotation editor, opened from the rotation screen, edits the working rotation level by level
    // and writes the rotations document on every change. It reads the custom palettes for the walk its
    // numbers step along. Its held preview draws through the rotation set the reconcile in the tick
    // keeps.
    kirpich::systems::installRotationEditor(dispatcher, settingsWiring, rotationWiring, &palettes);

    // The Controls screen, the page's third row. It edits the player's bindings, asks the platform for
    // the press to bind, and on every binding hands the platform the action map the bindings now derive
    // and writes them out - so a moved button works the moment it is moved, and still does next launch.
    kirpich::systems::installControlsScreen(
        dispatcher, settingsWiring,
        kirpich::systems::ControlsWiring{
            .controls = &controls,
            .listen   = [&platform] { platform.captureRequest(); },
            .captured = [&platform] { return platform.capturedSource(); },
            .apply =
                [&platform](const kirpich::Controls& current) {
                    platform.actions(kirpich::systems::actionMapFor(current));
                },
            .save = [&saves](const kirpich::Controls& current) {
                kirpich::saveControls(current, saves);
            },
        });

    // The screens a settings row opens: the ghost piece's, the fixes carousel, the name digits' and the
    // new-modes screen. What each one says and which flag it binds belong to the unit
    // (systems/enhancement_screens.h); what arrives from here is the settings they edit and the
    // seam a change fires, which is the same one every settings row already uses.
    const auto settingChanged = [&] {
        applySettings(settings);
        kirpich::saveSettings(settings, saves);
    };
    kirpich::systems::installEnhancementScreens(dispatcher, settings, settingChanged,
                                                settingsWiring);

    // The statistics: the toggle's own screen behind the settings row of that name, and the chooser
    // the title screen's stats item opens once the toggle is on. What each says and which flag it
    // binds belong to the unit (systems/stats_screens.h); what arrives from here is the settings and
    // the seam a change fires, the same one every settings row uses.
    kirpich::systems::installStatsScreens(dispatcher, settings, settingChanged, settingsWiring);
    kirpich::systems::installAchievementsScreen(dispatcher);

    // The screen a round that earned something leaves through, before it reaches its difficulty
    // screen. It is entered from the round exit below rather than from a menu, so nothing else
    // installs beside it.
    kirpich::systems::installAchievementNotice(dispatcher);

    // The screen a copy goes to when the other copy leaves the link mid-match. It is entered from the
    // link transport rather than from a menu.
    kirpich::systems::installLinkNotice(dispatcher);

    // The connect screens, where two-player Start leads while nobody is linked. They reach the network
    // through this wiring alone: the transport listens on the port the setup screen asks for and dials,
    // the discovery announces and hears, and the waiting screen shows the first address this machine
    // holds off the loopback.
    const kirpich::systems::ConnectWiring connectWiring{
        .host = [&transport](std::string_view,
                             std::uint16_t asked) -> std::optional<kirpich::systems::HostStarted> {
            if (const std::optional<std::uint16_t> port = transport.host(asked)) {
                return kirpich::systems::HostStarted{.port = *port};
            }
            return std::nullopt;
        },
        .hostRoom = [&transport, &room, &profile, &game, &settings](
                        std::string_view, std::uint16_t asked, int maxPlayers, kirpich::RoomKind kind,
                        int games) -> std::optional<kirpich::systems::HostStarted> {
            const std::optional<std::uint16_t> port = transport.host(asked);
            if (!port) {
                return std::nullopt;
            }
            room = kirpich::systems::Room{
                kirpich::linkedProfile(profile, kirpich::systems::profileFigures(game.stats, game.achievements),
                                       !settings.hideSinglePlayerStats),
                maxPlayers, kind, games};
            transport.serveRoom(room);
            return kirpich::systems::HostStarted{.port = *port};
        },
        .stopHosting   = [&transport] { transport.stopHosting(); },
        .approveJoiner = [&transport, &game] { transport.approve(game); },
        .declineJoiner = [&transport] { transport.decline(); },
        .announce      = [&discovery, &game] {
            const kirpich::AnnouncedRoom announced =
                game.room.hosting
                    ? kirpich::AnnouncedRoom{.kind       = static_cast<std::uint8_t>(game.room.kind),
                                             .count      = static_cast<std::uint8_t>(game.room.roster.size()),
                                             .maxPlayers = static_cast<std::uint8_t>(game.room.maxPlayers)}
                    : kirpich::AnnouncedRoom{};
            discovery.announce(game.connect.hostPort, game.connect.hostKeyed, game.connect.rules, announced);
        },
        .startSearch = [&discovery] { return discovery.listen(); },
        .stopSearch  = [&discovery] { discovery.stop(); },
        .hear        = [&discovery] { return discovery.hear(); },
        .dial =
            [&transport](std::string_view host, std::uint16_t port, std::string_view password) {
                return transport.dial(host, port, password);
            },
        .confirmJoin = [&transport] { transport.confirm(); },
        .cancelDial  = [&transport] { transport.reopen(); },
        .ownAddress = []() -> std::optional<std::string> {
            for (const retropp::net::Interface& iface : retropp::net::localAddresses()) {
                if (!iface.loopback && iface.address.find(':') == std::string::npos) {
                    return iface.address;
                }
            }
            return std::nullopt;
        },
        .backoffSeed = discovery.tag(),
    };
    kirpich::systems::installConnectScreens(dispatcher, connectWiring);

    // A room's screens: the lobby, the end-of-match screen, Room Updates, the tie-breaker screen and the choice
    // screen. They reach the room through the transport, which holds it on the host and hears it on a joiner.
    const kirpich::systems::RoomWiring roomWiring{
        .startMatch = [&transport, &game] { return transport.startRoomMatch(game); },
        .report     = [&transport, &game](bool won) { transport.reportResult(game, won); },
        .restart    = [&transport, &game] { transport.restartRoom(game); },
        .closeRoom  = [&game, &connectWiring] { kirpich::systems::stopHostingToGameRules(game, connectWiring); },
        .removePlayer = [&transport, &game](int seat) { transport.removeFromRoom(game, seat); },
        .endGame      = [&transport, &game] { transport.endRoom(game); },
        .markLastGame = [&transport, &game](bool last) { transport.markLastGame(game, last); },
    };
    kirpich::systems::installRoomScreens(dispatcher, roomWiring, connectWiring);

    // What the two screens that change the icon save with: the profile's document is written, and the icon,
    // once there is one, becomes the sheet the profile shows.
    const auto saveProfileAndIcon = [&saves, &renderer, &ownIcon](const kirpich::PlayerProfile& current) {
        kirpich::saveProfile(current, saves);
        if (current.iconEdited) {
            kirpich::render::uploadIcon(renderer, ownIcon, current.icon);
        }
    };

    // What the two screens that change the kept icons save with: the document is written, and the sheets follow.
    const auto saveCustomIconsAndSheets = [&saves, &renderer, &customSheets](const kirpich::CustomIcons& current) {
        kirpich::saveCustomIcons(current, saves);
        kirpich::render::syncCustomIconSheets(renderer, customSheets, current);
    };

    // The icon library, opened from the same menu, with the game's own faces and the icons the player has kept.
    const kirpich::systems::IconLibraryWiring iconLibraryWiring{
        .profile         = &profile,
        .save            = saveProfileAndIcon,
        .builtIn         = library.icons,
        .custom          = &customIcons,
        .saveCustomIcons = saveCustomIconsAndSheets,
    };
    kirpich::systems::installIconLibrary(dispatcher, iconLibraryWiring);

    // What the icon editor's dialogs offer: PNG files alone.
    const std::array<kirpich::assets::FileFilter, 1> kIconFileFilters{
        kirpich::assets::FileFilter{.name = "PNG image", .pattern = "png"},
    };

    // The icon editor, opened from the edit profile menu. The palette it shows the canvas under starts as the
    // player's and is the atlas's canvas palette alone, so stepping it changes no setting.
    const kirpich::systems::IconEditorWiring iconEditorWiring{
        .profile       = &profile,
        .save          = saveProfileAndIcon,
        .unpaintedIcon = kirpich::render::marioFacePixels,
        .settings      = &settings,
        .palettes      = &palettes,
        .applyPreview =
            [&renderer, &tiles](const kirpich::render::ShadeRamp& shades) {
                kirpich::render::updatePreviewPalette(renderer, tiles, shades);
            },
        .customIcons     = &customIcons,
        .saveCustomIcons = saveCustomIconsAndSheets,
        // `import icon` and `export icon`: the platform's dialog for a PNG, the request kept for the answer. A
        // dialog still up keeps the new request from opening, and that request is answered as cancelled.
        .openFile =
            [&iconFileDialog, &iconFileRequest, &platform,
             &kIconFileFilters](const kirpich::systems::IconFileRequest& request) {
                const bool opened =
                    request.kind == kirpich::systems::IconFileKind::IMPORT
                        ? iconFileDialog.openToRead("Import an icon", kIconFileFilters, platform.sdlWindow())
                        : iconFileDialog.openToWrite("Export the icon", kIconFileFilters, platform.sdlWindow());
                iconFileRequest = opened ? std::optional{request} : std::nullopt;
            },
        // The answer once the dialog has ended: the file chosen read into an icon, or the canvas written to it,
        // with `.png` on the end of a name typed without it. What fails is logged.
        .pollFile = [&iconFileDialog,
                     &iconFileRequest]() -> std::optional<kirpich::systems::IconFileAnswer> {
            using kirpich::systems::IconFileAnswer;
            using kirpich::systems::IconFileOutcome;
            if (!iconFileRequest) {
                return IconFileAnswer{.outcome = IconFileOutcome::CANCELLED};
            }
            const std::optional<kirpich::assets::FileDialogAnswer> answer = iconFileDialog.poll();
            if (!answer) {
                return std::nullopt;
            }
            const kirpich::systems::IconFileRequest request = *iconFileRequest;
            iconFileRequest.reset();
            switch (answer->end) {
                case kirpich::assets::FileDialogEnd::CANCELLED:
                    return IconFileAnswer{.outcome = IconFileOutcome::CANCELLED};
                case kirpich::assets::FileDialogEnd::FAILED:
                    spdlog::error("The file dialog could not be opened: {}",
                                  answer->error.empty() ? "no reason given" : answer->error);
                    return IconFileAnswer{.outcome = IconFileOutcome::FAILED};
                case kirpich::assets::FileDialogEnd::CHOSEN:
                    break;
            }
            if (request.kind == kirpich::systems::IconFileKind::IMPORT) {
                const std::optional<kirpich::ProfileIcon> icon = kirpich::assets::readIconFile(answer->path);
                return icon ? IconFileAnswer{.outcome = IconFileOutcome::DONE, .icon = *icon}
                            : IconFileAnswer{.outcome = IconFileOutcome::FAILED};
            }
            return IconFileAnswer{.outcome = kirpich::assets::writeIconFile(
                                                 kirpich::assets::withPngSuffix(answer->path), request.icon)
                                                 ? IconFileOutcome::DONE
                                                 : IconFileOutcome::FAILED};
        },
        // An import answered `icon library`: the library's custom grid, on the icon.
        .openCustomIconsAt =
            [iconLibraryWiring](kirpich::systems::GameContext& g, const kirpich::ProfileIcon& icon) {
                kirpich::systems::openCustomIconsAt(g, iconLibraryWiring, icon);
            },
    };
    kirpich::systems::installIconEditor(dispatcher, iconEditorWiring);

    // The profile screens, opened by the connection menu's `profile` row, and the notice two-player Start
    // opens while the player has no username. They edit the player's profile and write its document on every
    // change, and the edit profile menu's Hide My 1P Stats changes the settings as the settings screen does. The
    // reset chord leaves the profile alone, as it leaves the settings: neither is part of the game state.
    kirpich::systems::installProfileScreens(
        dispatcher, kirpich::systems::ProfileWiring{
                        .profile = &profile,
                        .save =
                            [&saves](const kirpich::PlayerProfile& current) {
                                kirpich::saveProfile(current, saves);
                            },
                        .openIconEditor =
                            [iconEditorWiring](kirpich::systems::GameContext& g) {
                                kirpich::systems::openIconEditor(g, iconEditorWiring);
                            },
                        .openIconLibrary =
                            [iconLibraryWiring](kirpich::systems::GameContext& g) {
                                kirpich::systems::openIconLibrary(g, iconLibraryWiring);
                            },
                        .settings = settingsWiring,
                    });

    kirpich::systems::SoundSystem sound;
    kirpich::systems::installSoundTick(dispatcher, sound, game);

    // The dance holds while its jingle plays, so the ending needs to ask the driver. Handing it the
    // real query is what ends the dance on a build that has sound; the default reports silence.
    kirpich::systems::installTypeBEndingHandlers(
        dispatcher, [&sound] { return sound.currentMusic().has_value(); }, nowNanos);

    // The two bonus endings. Without these the dance's height-5 fork and the game-over chain's
    // 100 000-point fork both write a state nothing implements, and the game stops where it should
    // launch something.
    kirpich::systems::installLaunchSceneHandlers(dispatcher, roundExit);

    // Both seams take the machine's raw byte source: the round's piece selection and the garbage
    // fill's per-cell pick each own their own logic and only ask the divider for a number.
    kirpich::systems::installGameplayHandlers(
        dispatcher, kirpich::systems::GameplayWiring{
                        .draw        = drawPiece,
                        // The demo hooks read the audio-fix setting when a demo ends: on, the end
                        // of a demo opens the sound driver's mute gate so the title music returns.
                        .demo        = kirpich::systems::demoHooks(
                            [&settings] { return settings.fixAudio; }),
                        .initGarbage = kirpich::vm::makeInitGarbageHook(
                            [&garbageFold] { return garbageFold(); }),
                        .softReset   = reset,
                        .now         = nowNanos,
                        // The achievement check runs when the game-over screen is left - after any
                        // rocket scene, so a topped-out round that earned one is seen. The rocket
                        // path leaves through the bonus scene, which takes the same seam.
                        .roundExit   = roundExit,
                    });

    // Two-player play, from the title screen through the round to the rematch. The master's piece list
    // and its starting garbage come from the same two byte sources a one-player round draws from, so
    // they stay on the one divider; the round is timed by the same clock, reads the driver for the
    // danger music, and takes the same reset chord. The player's profile names and pictures their side on
    // the height screen, in the round and on the result screens.
    const kirpich::systems::TwoPlayerWiring twoPlayerWiring{
        .draw         = drawPiece,
        .garbageFold  = [&garbageFold] { return garbageFold(); },
        .now          = nowNanos,
        .currentMusic = [&sound] { return sound.currentMusic(); },
        .softReset    = reset,
        .profile      = &profile,
    };
    kirpich::systems::installTwoPlayerSetupHandlers(dispatcher, twoPlayerWiring);
    kirpich::systems::installTwoPlayerRoundHandler(dispatcher, twoPlayerWiring);
    kirpich::systems::installTwoPlayerVictoryHandlers(dispatcher, &profile);

    // Start the machine: the boot path, then the player's saved top scores read back over the tables
    // it just cleared. bootGame owns that order — reversed, a launch would wipe the scores it had just
    // loaded — and it leaves the game at the copyright screen with the two menu selections the
    // following screens read.
    kirpich::systems::bootGame(game, saves);

    // A first launch asks its question first; the answer goes on to the copyright screen the boot left.
    if (firstLaunch) {
        kirpich::systems::openFirstLaunch(game);
    }

    // The session's own clock starts once the saved totals are in place, so this run's time is added
    // to them rather than measured from the clock's origin.
    kirpich::systems::beginSession(game, nowNanos());

    // Everything that ends the run arrives here: the settings screen's exit row, the window's close
    // button, and the platform's own quit gesture all raise the same pending exit, and the engine
    // drives this guard at a frame boundary before tearing down. What is being played is closed first,
    // so quitting mid-game records the round rather than discarding it and a last-round unlock is
    // saved, and the session's time goes down with it.
    loop.exitAction([closePlay, persistStats] {
        closePlay();
        persistStats();
        return retropp::ExitVerdict::Proceed;
    });

    // Leaving the screen and coming back, which happens on Android and never on the desktop. As the program
    // leaves, the statistics go down, since the system may end a program it has put away without the exit
    // above. As it comes back, a one-player round in play is paused, as Start pauses it, so a player who looked
    // away comes back to the pause; its played time stops at the moment it left. A two-player round is left
    // alone: its pause is a message to the other copy.
    std::uint64_t leftScreenAt = 0;
    platform.suspendAction([&leftScreenAt, nowNanos, persistStats] {
        leftScreenAt = nowNanos();
        persistStats();
    });
    platform.resumeAction([&game, &leftScreenAt] {
        kirpich::systems::pauseOnePlayerRoundInPlay(game, [&leftScreenAt] { return leftScreenAt; });
    });

    // ── Input ────────────────────────────────────────────────────────────────
    // The map carries every button's on-screen control beside its key and controller button, and the platform
    // is handed the controls those rows name. Both are handed over on every platform; the controls are shown and
    // pressed only where the buttons are on the screen (touchControlsFor). A rebinding hands over a new map
    // whose control rows are the same, so the controls are never handed over again.
    retropp::VirtualControls touchControls = kirpich::systems::touchControlsFor();
    platform.actions(kirpich::systems::actionMapFor(controls));
    platform.virtualControls(touchControls);

    // ── The loop ─────────────────────────────────────────────────────────────
    // Counted once per simulation tick and handed to the sprite bridge, where it goes into every
    // object's name. Objects here move a whole tile at a time and must arrive rather than glide, and
    // a name the renderer has not just seen is what tells it not to ease one frame's object into the
    // next's. See render/sprites.h.
    std::uint16_t simTicks = 0;

    // Alt+Enter, and Cmd+Enter on macOS — what people reach for without being told. It cannot be an
    // action binding: the engine's action map has no modifier concept, so the two keys are read from
    // SDL directly, which is what this port does where the engine has no opinion (DESIGN.md § 8 names
    // every place). Either modifier is accepted everywhere rather than one per
    // platform — nothing else in the game wants that combination. It sets the same setting the
    // screen's row sets and is written out the same way, so a player who goes fullscreen by chord and
    // quits comes back fullscreen. Held across ticks so the chord fires on the press, not every frame
    // the keys are down.
    bool fullscreenChordHeld = false;
    bool chordSwallowsEnter  = false;

    // Seeded with what the window was opened as, then kept current by SDL's own reports.
    FullscreenWatch fullscreen{.observed = settings.fullscreen};
    SDL_AddEventWatch(watchFullscreen, &fullscreen);

    // Set on the tick that changes the picture, for the next one to apply the fill the new picture takes.
    bool fillOwed = false;

    loop.simTick([&](const retropp::InputState& in) {
        // Which on-screen button a finger holds and whether they are shown, for the frame that draws them.
        touchControls.update(in, renderer);

        if (fillOwed) {
            fillOwed = false;
            applyFill(settings);
        }

        // Adopt whatever the window last reported, rather than trusting the setting to be whatever
        // the game last set it to. Adopted rather than re-applied — the window is already in this
        // state — and written out, because a player who left fullscreen by hand meant it as much as
        // one who used the settings row. The fill and the window's size follow the adopted state, so
        // leaving fullscreen through the system returns the picture to whole multiples, in a window
        // sized to the picture that is up now - which may not be the one it went fullscreen with.
        if (fullscreen.changed) {
            fullscreen.changed = false;

            // Tell the window what it already is. The setter ignores a value equal to the last one
            // set through it, and a change made outside the game never went through it — so without
            // this the next toggle back is read as "no change" and swallowed, and the row stops
            // working until it is toggled twice. Asserting the observed value costs nothing at the
            // window (it is already in that state) and leaves the setter able to see the next change.
            platform.window().fullscreen(fullscreen.observed);

            if (settings.fullscreen != fullscreen.observed) {
                settings.fullscreen = fullscreen.observed;
                applySettings(settings);
                kirpich::saveSettings(settings, saves);
            }
        }

        const bool enterDown = SDL_GetKeyboardState(nullptr)[SDL_SCANCODE_RETURN];
        const bool modifier  = (SDL_GetModState() & (SDL_KMOD_ALT | SDL_KMOD_GUI)) != 0;
        const bool chord     = modifier && enterDown;
        if (chord && !fullscreenChordHeld) {
            settings.fullscreen = !settings.fullscreen;
            applySettings(settings);
            kirpich::saveSettings(settings, saves);
            chordSwallowsEnter = true;
        }
        fullscreenChordHeld = chord;
        // The key has to come back up before Enter is the Start button again. Letting go of the
        // modifier first would otherwise leave Enter still down and newly unmasked, which the game
        // reads as a fresh press of Start.
        if (!enterDown) {
            chordSwallowsEnter = false;
        }

        // The divider free-runs with engine time: one tick's worth of cycles per sim tick keeps it
        // ticking between the draws and fills that read it. Without this it freezes and the piece
        // sequence degenerates into a counter.
        vm.advanceClock(config.timing.cpuCyclesPerTick());

        // Enter is also a Game Boy button - Start, unless the player moved it. The chord is a chord,
        // not a press of that button, so its actions are withheld for as long as the chord's key is
        // down — otherwise taking the game fullscreen also starts a round, pauses one, or skips a
        // screen.
        retropp::ActionSet held = kirpich::systems::heldActions(in);
        if (chord || chordSwallowsEnter) {
            const retropp::ActionSet onEnter =
                kirpich::systems::actionsOnKey(controls, SDL_SCANCODE_RETURN);
            for (int a = 0; a < retropp::kMaxActions; ++a) {
                const auto id = static_cast<retropp::ActionId>(a);
                if (onEnter.test(id)) held.set(id, false);
            }
        }

        // The link meets the protocol on either side of the dispatch and nowhere else. What arrived
        // since the last tick goes in first, so a transfer that completed during the last frame is
        // seen by this frame's handler - the point in the frame the original takes its serial
        // interrupt. After the dispatch comes the master's once-a-frame send, which the original makes
        // from its vertical-blank handler, and then whatever the frame queued goes out.
        //
        // A tick that starts with the cursor on a text field declares text input, so what the player
        // types reaches the field with this tick's buttons; leaving the field turns it off the next tick.
        // The mouse goes in with them, in the pixels of the screen that is up, and needs no asking for.
        //
        // A pause the other copy has just started or ended takes effect before the dispatch, and one it
        // has ended closes the settings screen this copy has over the round, so the dispatch finds the
        // round rather than the screen.
        if (kirpich::systems::textFieldFocused(game)) {
            platform.textInput();
        }
        // A room's host asks its player about a joiner only between matches: on the room's screens and the Room
        // menu, and on the approval screen raised over one of them.
        {
            using kirpich::GameState;
            const GameState state = game.flow.gameState;
            // Not on the Room menu over the host's own round: a joiner's approval waits for the match to end.
            const bool menuOffRound =
                state == GameState::ROOM_MENU && !kirpich::menuOverOwnRound(game.roomScreen.menu);
            transport.holdOpen(game.room.hosting &&
                               (state == GameState::ROOM_LOBBY || state == GameState::ROOM_RESULT ||
                                state == GameState::ROOM_UPDATES || state == GameState::ROOM_TIE_BREAK ||
                                state == GameState::ROOM_CHOICE || menuOffRound ||
                                state == GameState::HOST_APPROVAL));
        }
        transport.drain(game);

        // A profile that has just arrived brings its icon, which becomes a sheet here: once, on the tick it
        // arrives, before anything can draw it.
        if (game.link.opponentIconPending) {
            if (const auto& other = game.link.opponentProfile; other && other->iconEdited) {
                kirpich::render::uploadIcon(renderer, opponentIcon, other->icon);
            }
            game.link.opponentIconPending = false;
        }
        // And so does a seat's, when the room names one: once, before anything can draw it.
        for (const int seat : game.room.iconsPending) {
            const auto at = static_cast<std::size_t>(seat);
            if (seat >= 0 && at < game.room.roster.size() && at < roomIcons.size() &&
                game.room.roster[at].iconEdited) {
                kirpich::render::uploadIcon(renderer, roomIcons[at], game.room.roster[at].icon);
            }
        }
        game.room.iconsPending.clear();

        kirpich::systems::twoPlayerPauseBeat(game, nowNanos);
        // A match the host has just started that this copy plays closes the settings it has open over the match
        // it was watching, so the dispatch finds the watched match, which takes the new one up.
        kirpich::systems::leaveSettingsForMatch(game);
        dispatcher.tick(game, held, in.textEntered(),
                        kirpich::render::pointerInScreen(
                            kirpich::systems::pointerState(in),
                            kirpich::render::screenOffsetX(
                                renderer.viewport(), kirpich::systems::twoPlayerRoundOnScreen(game))));
        kirpich::systems::linkBeat(game);
        transport.send(game);

        // The frame's last beat. The original runs these in its vertical-blank handler, after the
        // dispatch and the timers the dispatcher already ran (tetris.asm:214-249), and the line-clear
        // cadences are counted in that order: the flash advances a pass every ten frames from here,
        // and the field wipe steps one row per frame. Each one gates itself, so they are called every
        // frame and act only when they have something to do. Without this beat a round stops after its
        // first lock — the piece that landed never clears and the next one never spawns.
        kirpich::systems::animateLineClear(game, drawPiece, riseFloor);
        kirpich::systems::playingFieldWipeTick(game, drawPiece, riseFloor);
        kirpich::systems::updateScoreboard(game);
        kirpich::systems::redrawScore(game);
        kirpich::systems::drawTopScoresToVram(game);

        // The round's palette, when the level's is on: derive what this tick wants and rewrite the
        // rotation set only when it differs from what the set holds. Here and not in the render
        // callback, because the set's colors are state the frame reads, not a thing drawing decides;
        // and here rather than in the round init and the level-up, so no ported handler learns about
        // palettes and no third site can be forgotten. After the beats above, so a level-up during
        // the field wipe is drawn on the tick it happens.
        kirpich::systems::reconcileRotationPalette(
            settings, rotations.working, game, tiles.rotationShades,
            [&renderer, &tiles](const kirpich::render::ShadeRamp& shades) {
                kirpich::render::updateRotationPalette(renderer, tiles, shades);
            });

        // The picture, when this tick's game calls for the other one: wider as two-player play starts,
        // back as it ends. The frame drawn from this tick keeps its size, and the next tick's frame is
        // the first at the new one, so the fill waits for that tick.
        if (const kirpich::systems::Picture now = kirpich::systems::pictureFor(game);
            now != appliedPicture) {
            appliedPicture = now;
            applyWindow(settings);
            fillOwed = true;
        }

        ++simTicks;
    });

    // Held across frames so each layer's borrowed span stays valid for the whole submission, and so
    // containers that never change size are not reallocated sixty times a second.
    std::vector<retropp::TileCell> cells;
    std::vector<retropp::Sprite>   sprites;

    // Every frame goes out through here. It is placed in the picture in force, so no screen knows which
    // one that is: at the left in the Game Boy's picture and for a two-player round, centered for every
    // other two-player screen (src/render/picture.h). The DMG look goes over the picture, on every screen
    // or on none, the DMG screen included. The on-screen buttons go in last, after the placing, which
    // would otherwise move them with the screen; the renderer draws them over the finished picture and
    // its effects, so the look never covers them.
    const auto submit = [&renderer, &settings, &game, &touchControls,
                         dmgStage](retropp::FrameDrawState& frame) {
        const retropp::ViewportResolution picture = renderer.viewport();
        kirpich::render::placeInPicture(
            frame, picture,
            kirpich::render::screenOffsetX(picture, kirpich::systems::twoPlayerRoundOnScreen(game)));
        if (const auto look = kirpich::render::dmgModeEffect(settings, dmgStage)) {
            frame.postEffects.push_back(*look);
        }
        touchControls.draw(frame, renderer);
        renderer.renderFrame(frame);
    };

    // The kind of controller whose printed names a screen shows: the first one connected, when there are
    // several, and an Xbox pad when there is none.
    const auto padFamilyInHand = [&platform] {
        const std::vector<retropp::GamepadInfo> pads = platform.connectedGamepads();
        return pads.empty() ? retropp::ControllerType::Standard : pads.front().family;
    };

    loop.renderLoop([&] {
        // The palette this frame draws through: the level's, through the atlas's rotation set, while
        // a round is up and its palette follows the level; otherwise the player's own - the built-in
        // ramp they chose, or the custom set while their custom palette is in use. One derivation,
        // read once.
        const std::uint8_t paletteIndex =
            kirpich::systems::framePaletteIndex(settings, rotations.working, game);

        // The achievements screen is built from its own components: it hands back the layers it is,
        // so its frame is those rather than the background map and the object buffer every screen the
        // cartridge had goes through. Nothing below runs for it, and it writes neither of them.
        if (kirpich::render::achievementScreenShown(game.flow.gameState)) {
            retropp::FrameDrawState screen;
            screen.layers = kirpich::render::AchievementsScreen(
                game.achievementScreen, game.achievements, game.screens.cursorVisible, tiles,
                paletteIndex);
            submit(screen);
            return;
        }

        // The end-of-round notice is built the same way, from what the round-end check queued.
        if (kirpich::render::achievementNoticeShown(game.flow.gameState)) {
            retropp::FrameDrawState screen;
            screen.layers = kirpich::render::AchievementNotice(
                kirpich::systems::achievementOnNotice(game), tiles, paletteIndex);
            submit(screen);
            return;
        }

        // The first-launch question is built the same way: its words, its three choices and the cursor.
        if (kirpich::render::firstLaunchShown(game.flow.gameState)) {
            retropp::FrameDrawState screen;
            screen.layers = kirpich::render::FirstLaunchScreen(game.firstLaunch, game.screens.cursorVisible,
                                                               tiles, paletteIndex);
            submit(screen);
            return;
        }

        // The dropped-link notice is built the same way: an icon and two words. So is the notice a player the
        // room's host removed sees: the icon and three lines.
        if (kirpich::render::linkNoticeShown(game.flow.gameState)) {
            retropp::FrameDrawState screen;
            screen.layers = kirpich::render::LinkNotice(tiles, paletteIndex, game.link.roomClosedByHost);
            submit(screen);
            return;
        }
        if (kirpich::render::removedNoticeShown(game.flow.gameState)) {
            retropp::FrameDrawState screen;
            screen.layers = kirpich::render::RemovedNotice(tiles, paletteIndex);
            submit(screen);
            return;
        }

        // So are the connect screens. The waiting screen shows this machine's address, asked once a
        // frame and only while it is up, and the notices show the other player's card.
        if (kirpich::render::connectScreenShown(game.flow.gameState)) {
            std::string ownAddress;
            if (game.flow.gameState == kirpich::GameState::HOST_WAITING) {
                ownAddress = connectWiring.ownAddress().value_or(std::string{});
            }
            retropp::FrameDrawState screen;
            screen.layers = kirpich::render::ConnectScreen(
                game.connect, game.flow.gameState, game.flow.twoPlayerRules, ownAddress,
                game.link.opponentProfile, opponentIcon, game.screens.cursorVisible, tiles,
                paletteIndex, game.room);
            submit(screen);
            return;
        }

        // So is a room's match as a seated player who does not play it watches it: the master's round, with the
        // challenger's field beside it, and the winner's victory screen, as their copies relay them.
        if (kirpich::render::spectateShown(game.flow.gameState)) {
            retropp::FrameDrawState screen;
            screen.layers = kirpich::render::SpectateScreen(game.room, game.flow.twoPlayerRules, roomIcons, library,
                                                            simTicks, tiles, paletteIndex);
            submit(screen);
            return;
        }

        // So are a room's screens, and a Host Game's end-of-match screen.
        if (kirpich::render::roomScreenShown(game.flow.gameState)) {
            // The host's lobby can show, on the page above its roster, where the room can be reached.
            std::string ownAddress;
            kirpich::render::RoomConnection connection;
            if (game.room.hosting && game.roomScreen.connectionShown) {
                ownAddress         = connectWiring.ownAddress().value_or(std::string{});
                connection.address = ownAddress;
                connection.port    = game.connect.hostPort;
                if (game.connect.hostKeyed) {
                    connection.password = kirpich::systems::textFieldValue(game.connect.password);
                }
            }
            retropp::FrameDrawState screen;
            screen.layers = kirpich::render::RoomScreen(
                game.roomScreen, game.room, game.flow.gameState, game.flow.twoPlayerRules, game.multiplayer.role,
                game.link.opponentProfile, opponentIcon, roomIcons, game.screens.cursorVisible, tiles, paletteIndex,
                connection);
            submit(screen);
            return;
        }

        // And the profile screens. The figures are read from the records as the frame is built, so what is on
        // the screen is what the statistics and the achievements hold. Another player's profile, opened from the
        // Room menu, is theirs as their seat holds it, the face of the role their seat plays standing in for an
        // undrawn icon.
        if (kirpich::render::profileScreenShown(game.flow.gameState)) {
            const std::optional<std::uint8_t> seat = game.profileScreen.viewingSeat;
            const kirpich::render::ProfileSubject subject =
                seat && *seat < game.room.roster.size() && *seat < roomIcons.size()
                    ? kirpich::render::subjectOf(game.room.roster[*seat], roomIcons[*seat],
                                                 *seat == 0 ? kirpich::SerialRole::MASTER
                                                            : kirpich::SerialRole::SLAVE)
                    : kirpich::render::ownProfileSubject(
                          profile, kirpich::systems::profileFigures(game.stats, game.achievements), ownIcon);
            retropp::FrameDrawState screen;
            screen.layers = kirpich::render::ProfileScreen(game.profileScreen, game.flow.gameState, subject,
                                                           settings.hideSinglePlayerStats,
                                                           game.screens.cursorVisible, tiles, paletteIndex);
            submit(screen);
            return;
        }

        // The icon editor and the icon library, which they open.
        if (kirpich::render::iconEditorShown(game.flow.gameState)) {
            retropp::FrameDrawState screen;
            screen.layers = kirpich::render::IconEditorScreen(game.iconEditor, game.screens.cursorVisible, tiles,
                                                              paletteIndex, &customIcons, padFamilyInHand());
            submit(screen);
            return;
        }
        if (kirpich::render::iconLibraryShown(game.flow.gameState)) {
            retropp::FrameDrawState screen;
            screen.layers = kirpich::render::IconLibraryScreen(game.iconLibrary, library, customSheets,
                                                               game.screens.cursorVisible, tiles, paletteIndex);
            submit(screen);
            return;
        }

        // The settings screen, over whatever it was opened from.
        if (kirpich::render::settingsScreenShown(game.flow.gameState)) {
            retropp::FrameDrawState screen;
            screen.layers = kirpich::render::SettingsScreen(
                game.screens, settings, kirpich::systems::settingsOverTwoPlayerRound(game),
                kirpich::systems::controlsRowLocked(settingsWiring), game.screens.cursorVisible, tiles,
                paletteIndex);
            submit(screen);
            return;
        }

        // The question the settings screen asks before a row erases something or ends the game.
        if (kirpich::render::resetConfirmShown(game.flow.gameState)) {
            retropp::FrameDrawState screen;
            screen.layers = kirpich::render::ResetConfirm(game.screens, game.screens.cursorVisible, tiles,
                                                          paletteIndex);
            submit(screen);
            return;
        }

        // The About page above the settings screen's first page, with the build's version.
        if (game.flow.gameState == kirpich::GameState::ABOUT_SCREEN) {
            retropp::FrameDrawState screen;
            screen.layers = kirpich::render::AboutScreen(KIRPICH_VERSION, tiles, paletteIndex);
            submit(screen);
            return;
        }

        // The screens the settings screen's enhancement rows open: the carousels, each showing what its instance
        // was installed with, and the new-modes screen.
        if (kirpich::render::carouselScreenShown(game.flow.gameState)) {
            retropp::FrameDrawState screen;
            screen.layers = kirpich::render::CarouselScreen(
                game.screens, kirpich::systems::carouselWiringFor(game.flow.gameState),
                game.screens.cursorVisible, tiles, paletteIndex);
            submit(screen);
            return;
        }
        if (kirpich::render::modeScreenShown(game.flow.gameState)) {
            retropp::FrameDrawState screen;
            screen.layers = kirpich::render::ModeScreen(game.screens, kirpich::systems::modeScreenWiring(),
                                                        game.screens.cursorVisible, tiles, paletteIndex);
            submit(screen);
            return;
        }

        // The statistics screen, showing what its instance was installed with, and the pages its rows open.
        if (kirpich::render::listScreenShown(game.flow.gameState)) {
            retropp::FrameDrawState screen;
            screen.layers = kirpich::render::ListScreen(game.screens, game,
                                                        kirpich::systems::listWiringFor(game.flow.gameState),
                                                        game.screens.cursorVisible, tiles, paletteIndex);
            submit(screen);
            return;
        }
        if (kirpich::render::statsPagesShown(game.flow.gameState)) {
            retropp::FrameDrawState screen;
            screen.layers = kirpich::render::StatsPagesScreen(
                game.screens, game.stats, kirpich::systems::achievementsUnlocked(game),
                kirpich::systems::achievementsTotal(), game.screens.cursorVisible, tiles, paletteIndex);
            submit(screen);
            return;
        }

        // The screens built from their own components, picked by the state the game is in. Each one
        // reads the settings it shows straight from the player's settings, so a change made from
        // outside it - the fullscreen shortcut - is on the screen the frame it happens.
        switch (game.flow.gameState) {
            case kirpich::GameState::DISPLAY_SETTINGS: {
                retropp::FrameDrawState screen;
                screen.layers = kirpich::render::DisplaySettingsScreen(
                    game.displaySettings, settings,
                    kirpich::systems::pictureFor(game) == kirpich::systems::Picture::TWO_PLAYER,
                    game.screens.cursorVisible, tiles);
                submit(screen);
                return;
            }
            case kirpich::GameState::DMG_SCREEN: {
                retropp::FrameDrawState screen;
                screen.layers = kirpich::render::DmgScreen(
                    game.dmgScreen, settings, game.screens.cursorVisible, tiles);
                submit(screen);
                return;
            }
            case kirpich::GameState::PALETTE_SETTINGS: {
                retropp::FrameDrawState screen;
                screen.layers = kirpich::render::PaletteSettingsScreen(
                    game.paletteSettings, settings, palettes, game.screens.cursorVisible, tiles);
                submit(screen);
                return;
            }
            case kirpich::GameState::PALETTE_EDITOR: {
                retropp::FrameDrawState screen;
                screen.layers = kirpich::render::PaletteEditorScreen(
                    game.paletteEditor, settings, palettes, game.screens.cursorVisible, tiles);
                submit(screen);
                return;
            }
            case kirpich::GameState::PALETTE_ROTATION: {
                retropp::FrameDrawState screen;
                screen.layers = kirpich::render::PaletteRotationScreen(
                    game.rotationScreen, settings, rotations, game.screens.cursorVisible, tiles);
                submit(screen);
                return;
            }
            case kirpich::GameState::ROTATION_EDITOR: {
                retropp::FrameDrawState screen;
                screen.layers = kirpich::render::RotationEditorScreen(
                    game.rotationEditor, settings, rotations, palettes, game.screens.cursorVisible,
                    tiles);
                submit(screen);
                return;
            }
            case kirpich::GameState::CONTROLS_SETTINGS: {
                retropp::FrameDrawState screen;
                screen.layers = kirpich::render::ControlsScreen(
                    game.controlsScreen, controls, padFamilyInHand(), game.screens.cursorVisible, tiles,
                    paletteIndex);
                submit(screen);
                return;
            }
            default:
                break;
        }

        kirpich::render::composeBackground(game.display, tiles, cells, paletteIndex);
        // The big winner's head is left out while the player's icon stands in for it, on Mario's victory screen
        // and Luigi's alike, so it does not show through the icon's transparent pixels. So are Mario's raised
        // hands while their picture is drawn in their place.
        const kirpich::systems::TwoPlayerSides winnerSides = kirpich::systems::twoPlayerSides(game, &profile);
        const kirpich::systems::TwoPlayerSide& winnerSide =
            game.multiplayer.role == kirpich::SerialRole::MASTER ? winnerSides.master : winnerSides.slave;
        std::vector<std::size_t> hiddenObjects = kirpich::render::winnerHeadObjects(game, winnerSide, ownIcon);
        const std::vector<std::size_t> hiddenHands = kirpich::render::winnerHandObjects(
            game, winnerSide, kirpich::render::iconWearsShoulders(library, profile.icon), tiles);
        hiddenObjects.insert(hiddenObjects.end(), hiddenHands.begin(), hiddenHands.end());
        kirpich::render::composeSprites(game.engine, game.oamSources, game.display.sheet, simTicks,
                                        tiles, sprites, paletteIndex, hiddenObjects);

        retropp::FrameDrawState frame;

        // The heart-mode indicator, beside a difficulty screen's heading. Gated rather than written
        // into the map, so leaving the screen takes it off the display with nothing to undo.
        if (const auto heart = kirpich::render::heartIndicatorSprite(
                game.flow.gameState, game.flow.heartMode, tiles, paletteIndex)) {
            sprites.push_back(*heart);
        }

        // The Type C difficulty screen's rise values. They are two glyphs each where the stored box
        // holds one, so they are placed by pixel inside the compartments the box already has rather
        // than written into cells.
        if (kirpich::render::riseValuesShown(game.flow.gameState, game.flow.gameType)) {
            // The chosen rise is marked wherever the screen is up, the way Type B leaves both its
            // cursors on screen. It blinks only while the rise box is the one being walked; everywhere
            // else it holds, so the value the round is set to is always readable.
            const kirpich::render::RiseSelection selection{
                .rise            = game.flow.typeCRise,
                .selectedVisible = game.flow.gameState != kirpich::GameState::TYPE_C_RISE_SELECTION ||
                                   game.screens.cursorVisible,
            };
            const auto values =
                kirpich::render::riseValueSprites(selection, tiles, paletteIndex);
            sprites.insert(sprites.end(), values.begin(), values.end());
        }

        // The top-score name entry's up and down arrows over the picked cell, while the mouse is over the
        // picture (render/top_score_name_arrows.h).
        if (kirpich::systems::topScoreNaming(game)) {
            const kirpich::render::Sprites arrows = kirpich::render::TopScoreNameArrows(
                game.selectionScreens.mouseHere, game.highScores.newScoreRank,
                game.highScores.nameEntryColumn, tiles, paletteIndex);
            sprites.insert(sprites.end(), arrows.begin(), arrows.end());
        }

        // The one-player selection screens' back and forward arrows, while the mouse is over the picture; the
        // forward arrow grows and shrinks with the simulation's ticks (systems/menu_screens.h § The arrows).
        if (kirpich::systems::selectionArrowsShown(game)) {
            const bool mouseHere = game.selectionScreens.mouseHere;
            for (const kirpich::render::Sprites& arrow :
                 {kirpich::render::BackButton(mouseHere, tiles, paletteIndex),
                  kirpich::render::ForwardButton(mouseHere, simTicks, tiles, paletteIndex)}) {
                sprites.insert(sprites.end(), arrow.begin(), arrow.end());
            }
        }

        // The two players on the cartridge's two-player screens: an icon where a player's face would be, the
        // title's names when they do not fit on one line, and the usernames, the won rounds' icons and the
        // winner's on a result screen, over what the handler left for them. Each reads the answer the handlers wrote the map from.
        kirpich::render::Regions titlePlates;
        {
            const kirpich::systems::TwoPlayerSides sides =
                kirpich::systems::twoPlayerSides(game, &profile);
            const bool  ownIsMaster = game.multiplayer.role == kirpich::SerialRole::MASTER;
            const auto& masterIcon  = ownIsMaster ? ownIcon : opponentIcon;
            const auto& slaveIcon   = ownIsMaster ? opponentIcon : ownIcon;
            const auto add = [&sprites](const kirpich::render::Sprites& more) {
                sprites.insert(sprites.end(), more.begin(), more.end());
            };
            if (kirpich::render::twoPlayerHeightFacesShown(game)) {
                add(kirpich::render::HeightScreenIcons(sides, masterIcon, slaveIcon, tiles, paletteIndex));
            }
            if (kirpich::render::twoPlayerHeightScreenShown(game)) {
                add(kirpich::render::StackedTitleNames(sides, tiles, paletteIndex));
                titlePlates = kirpich::render::StackedTitlePlates(sides, tiles, paletteIndex);
            }
            if (kirpich::systems::twoPlayerRoundOnScreen(game)) {
                add(kirpich::render::RoundIcon(ownIsMaster ? sides.master : sides.slave, ownIcon, tiles,
                                               paletteIndex));
            }
            // The countdown before the round, inside both fields.
            if (kirpich::render::countdownShown(game.flow.gameState)) {
                namespace get_ready = kirpich::render::get_ready;
                add(kirpich::render::FieldCountdown(get_ready::kOwnFieldX, game.getReady.count, tiles,
                                                    paletteIndex));
                add(kirpich::render::FieldCountdown(get_ready::kOtherFieldX, game.getReady.count, tiles,
                                                    paletteIndex));
            }
            if (kirpich::render::twoPlayerResultShown(game)) {
                const kirpich::GameRules& rules = game.flow.twoPlayerRules;
                add(kirpich::render::ResultNames(sides, game.multiplayer, rules, tiles, paletteIndex));
                add(kirpich::render::ResultIcons(sides, game.multiplayer, rules, masterIcon, slaveIcon, tiles,
                                                 paletteIndex));
                add(kirpich::render::ResultTallies(game.multiplayer, rules, tiles, paletteIndex));
                const bool wearsShoulders = kirpich::render::iconWearsShoulders(library, profile.icon);
                add(kirpich::render::WinnerShoulders(game, ownIsMaster ? sides.master : sides.slave,
                                                     wearsShoulders, tiles, paletteIndex));
                add(kirpich::render::WinnerRaisedHands(game, ownIsMaster ? sides.master : sides.slave,
                                                       wearsShoulders, tiles, paletteIndex));
                add(kirpich::render::WinnerRaisedArms(game, ownIsMaster ? sides.master : sides.slave,
                                                      wearsShoulders, tiles, paletteIndex));
                add(kirpich::render::WinnerIcon(game, ownIsMaster ? sides.master : sides.slave, ownIcon, tiles,
                                                paletteIndex));
            }
        }

        // The opponent's side of a two-player round: their falling piece among the sprites, and their
        // field on a layer of its own, in the width the two-player picture adds.
        if (kirpich::systems::twoPlayerRoundOnScreen(game)) {
            const auto piece = kirpich::render::OpponentPiece(game.link.opponent, simTicks, tiles,
                                                              paletteIndex);
            sprites.insert(sprites.end(), piece.begin(), piece.end());
            frame.layers.push_back(kirpich::render::TileLayer(
                kirpich::render::kOpponentFieldLayerKey, kirpich::render::kOpponentFieldLayerZ,
                kirpich::render::OpponentField(game.link.opponent, tiles, paletteIndex),
                kirpich::render::kOpponentFieldCols,
                static_cast<int>(kirpich::render::kVisibleRows),
                {.scroll = {.x = -kirpich::render::kOpponentFieldX}}));
        }

        // A two-player pause stays on the map in play, so its pause screen goes over it. A room host's pause
        // carries the room hint, Select opening the Room menu there.
        if (kirpich::render::twoPlayerPauseShown(game)) {
            for (retropp::DrawLayer& layer : kirpich::render::TwoPlayerPauseScreen(
                     /*canContinue=*/game.link.pausedHere, /*roomHint=*/kirpich::systems::hostsRoomRound(game),
                     /*mouseHere=*/game.screens.pauseMouseHere, tiles, paletteIndex)) {
                frame.layers.push_back(std::move(layer));
            }
        }
        // A one-player pause is its own map; while the mouse is over the picture its words say to click, the paused
        // field drawn over the map's with them.
        if (kirpich::render::mousePauseFieldShown(game)) {
            frame.layers.push_back(kirpich::render::MousePauseField(tiles, paletteIndex));
        }

        retropp::DrawLayer background = kirpich::render::backgroundLayer(cells, kViewport);

        // The shadow of the falling piece, when it is asked for - by the player's setting in a
        // one-player round, by the host's rule in a two-player one: the silhouette of each of the
        // piece's own sprites, moved down to where it would land — drawn from the piece rather than
        // from a description of one. It rides the background layer so the piece passes in front of it;
        // on the frame it would grade the piece too. Nothing in the simulation reads it.
        if (kirpich::render::ghostPieceOn(game, settings)) {
            background.regions =
                kirpich::render::ghostPieceRegions(game, tiles, simTicks, paletteIndex);
        }
        // The white under a stacked title's names, over the screen's pattern and under the letters.
        background.regions.insert(background.regions.end(), titlePlates.begin(), titlePlates.end());

        frame.layers.push_back(std::move(background));
        frame.layers.push_back(kirpich::render::spriteLayer(sprites, kViewport));
        submit(frame);
    });

    retropp::WindowedHost{loop, platform}.run();
    return EXIT_SUCCESS;
}
