# Port library — main.cpp excluded so tests can link the lib without
# pulling in the program entry point. Polyrhythm (retropp::engine) is the
# platform boundary; it is linked PUBLIC so the binary and tests see the
# retropp:: surface transitively.
add_library(kirpich-lib STATIC
    assets/asset_root.cpp
    assets/presence.cpp
    assets/first_start.cpp
    assets/file_dialog.cpp
    assets/icon_file.cpp
    assets/extract.cpp
    assets/png_writer.cpp
    assets/winner_pictures.cpp
    assets/window_icon.cpp
    data/charmap.cpp
    data/gravity.cpp
    data/scoring.cpp
    state/achievement_persistence.cpp
    state/controls.cpp
    state/custom_icons.cpp
    state/custom_palettes.cpp
    state/custom_rotations.cpp
    state/high_score_persistence.cpp
    state/player_profile.cpp
    state/settings.cpp
    state/settings_preset.cpp
    state/stats_persistence.cpp
    systems/achievement_notice.cpp
    systems/achievements.cpp
    systems/achievements_screen.cpp
    systems/controls.cpp
    systems/input.cpp
    systems/game_state_dispatcher.cpp
    systems/boot.cpp
    systems/piece.cpp
    systems/line_clear.cpp
    systems/scoring.cpp
    systems/menu_screens.cpp
    systems/mode_screen.cpp
    systems/carousel_screen.cpp
    systems/list_screen.cpp
    systems/page_screen.cpp
    systems/enhancement_screens.cpp
    systems/stats_screens.cpp
    systems/title_screens.cpp
    systems/serial_link.cpp
    systems/link_notice.cpp
    systems/link_transport.cpp
    systems/link_discovery.cpp
    systems/opponent_field.cpp
    systems/spectate.cpp
    systems/picture.cpp
    systems/field_row.cpp
    systems/name_entry.cpp
    systems/text_field.cpp
    systems/number_entry.cpp
    systems/selector.cpp
    systems/text_input.cpp
    systems/touch_controls.cpp
    systems/two_player_names.cpp
    systems/two_player_round.cpp
    systems/two_player_setup.cpp
    systems/two_player_victory.cpp
    systems/gameplay.cpp
    systems/type_b_ending.cpp
    systems/launch_scenes.cpp
    systems/high_scores.cpp
    systems/demo.cpp
    systems/readouts.cpp
    systems/rising_floor.cpp
    systems/room/room.cpp
    systems/screen.cpp
    systems/settings_screen.cpp
    systems/controls_screen.cpp
    systems/display_settings_screen.cpp
    systems/palette_settings_screen.cpp
    systems/palette_walk.cpp
    systems/rotation_walk.cpp
    systems/frame_palette.cpp
    systems/profile_figures.cpp
    systems/yes_no_question.cpp
    systems/sound.cpp
    systems/sprite_renderer.cpp
    systems/stats.cpp
    render/tile_atlas.cpp
    render/icon_sheet.cpp
    render/icon_library.cpp
    render/face_pixels.cpp
    render/raised_arm_pixels.cpp
    render/raised_hand_pixels.cpp
    render/sheet_tile.cpp
    render/shoulders_pixels.cpp
    render/background.cpp
    render/components/arrow.cpp
    render/components/backdrop.cpp
    render/components/background_layer.cpp
    render/components/sprite_layer.cpp
    render/components/tile_layer.cpp
    render/components/selection_corners.cpp
    render/components/glyphs.cpp
    render/components/page_arrows.cpp
    render/components/piece_shape.cpp
    render/components/piece_preview.cpp
    render/components/palette_preview.cpp
    render/components/preview_backdrop.cpp
    render/components/color_swatch.cpp
    render/components/yes_no_question.cpp
    render/components/back_button.cpp
    render/components/forward_button.cpp
    render/mouse_pause_field.cpp
    render/components/body_lines.cpp
    render/components/heart_glyph.cpp
    render/components/text_field.cpp
    render/components/number_entry.cpp
    render/components/selector.cpp
    render/components/name_entry.cpp
    render/components/question_mark.cpp
    render/components/profile_icon.cpp
    render/components/role_face.cpp
    render/components/notice_lines.cpp
    render/components/box_border.cpp
    render/components/player_card.cpp
    render/components/sliding_piece.cpp
    render/components/warning_icon.cpp
    render/components/warning_notice.cpp
    render/opponent_field.cpp
    render/watched.cpp
    render/two_player_names.cpp
    render/two_player_pause.cpp
    render/picture.cpp
    render/sprites.cpp
    render/screens/achievements/badge.cpp
    render/screens/achievements/badge_grid.cpp
    render/screens/achievements/badge_panel.cpp
    render/screens/achievements/banner.cpp
    render/screens/achievements/notice.cpp
    render/screens/icon_editor/canvas.cpp
    render/screens/icon_editor/header_buttons.cpp
    render/screens/icon_editor/help_page.cpp
    render/screens/icon_editor/icon_editor.cpp
    render/screens/icon_editor/screen.cpp
    render/screens/icon_editor/sidebar.cpp
    render/screens/icon_editor/tool_icon.cpp
    render/screens/icon_library/icon_library.cpp
    render/screens/icon_library/screen.cpp
    render/screens/get_ready/get_ready.cpp
    render/screens/get_ready/screen.cpp
    render/screens/room/card_list.cpp
    render/screens/room/room_screens.cpp
    render/screens/room/roster.cpp
    render/screens/room/screen.cpp
    render/screens/room/spectate_screen.cpp
    render/screens/link_notice/link_notice.cpp
    render/screens/achievements/screen.cpp
    render/screens/controls/names.cpp
    render/screens/controls/restore_confirm.cpp
    render/screens/controls/screen.cpp
    render/screens/connect/connect.cpp
    render/screens/connect/connection_info.cpp
    render/screens/connect/menu_rows.cpp
    render/screens/connect/room_lines.cpp
    render/screens/connect/screen.cpp
    render/screens/connect/status_line.cpp
    render/screens/display_settings/screen.cpp
    render/screens/dmg_screen/dmg_screen.cpp
    render/screens/dmg_screen/screen.cpp
    render/screens/first_launch/first_launch.cpp
    render/screens/first_launch/screen.cpp
    render/screens/palette_editor/palette_editor.cpp
    render/screens/palette_editor/screen.cpp
    render/screens/palette_rotation/level_grid_digits.cpp
    render/screens/palette_rotation/level_grid_swatches.cpp
    render/screens/palette_rotation/rotation_screen.cpp
    render/screens/palette_rotation/screen.cpp
    render/screens/rotation_editor/level_cells.cpp
    render/screens/rotation_editor/level_cell_swatches.cpp
    render/screens/rotation_editor/rotation_editor.cpp
    render/screens/rotation_editor/screen.cpp
    render/screens/profile/profile.cpp
    render/screens/profile/screen.cpp
    render/screens/palette_settings/ramp_swatch.cpp
    render/screens/palette_settings/screen.cpp
    render/screens/settings/reset_confirm.cpp
    render/screens/settings/screen.cpp
    render/screens/carousel/screen.cpp
    render/screens/mode_screen/screen.cpp
    render/screens/list/screen.cpp
    render/screens/page/page_frame.cpp
    render/screens/stats_pages/pieces_grid.cpp
    render/screens/stats_pages/screen.cpp
    render/screens/stats_pages/stat_line.cpp
    render/screens/stats_pages/stats_pages.cpp
    render/screens/about/about.cpp
    render/screens/about/screen.cpp
    render/config_section.cpp
    render/dmg_mode.cpp
    render/ghost_piece.cpp
    render/heart_indicator.cpp
    render/top_score_name_arrows.cpp
    render/type_c_difficulty.cpp
    vm/piece_random.cpp
    vm/garbage_fill.cpp
)
target_include_directories(kirpich-lib PUBLIC
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/src
)

# Development builds resolve the asset root to the project tree, so a developer who has run
# scripts/setup-dev-assets exercises the shipped load path against the real files without
# copying anything next to the binary. A distributable turns this off, and assets resolve to the
# player's own directory — the same place their save file goes, per-user or portable, which is where
# the extractor writes them. Off by default on Android, where the project tree cannot be reached from the
# device and its path does not belong in the APK.
if(ANDROID)
    set(kirpich_dev_asset_root_default OFF)
else()
    set(kirpich_dev_asset_root_default ON)
endif()
option(KIRPICH_DEV_ASSET_ROOT "Resolve the asset root to the project tree (development builds)"
       ${kirpich_dev_asset_root_default})
if(KIRPICH_DEV_ASSET_ROOT)
    target_compile_definitions(kirpich-lib PUBLIC KIRPICH_PROJECT_ROOT="${CMAKE_SOURCE_DIR}")
endif()
target_link_libraries(kirpich-lib PUBLIC
    retropp::engine
    spdlog::spdlog_header_only
)
target_compile_features(kirpich-lib PUBLIC cxx_std_20)

# The piece randomizer's draw core is an SM83 routine registered from src/vm/random.asm
# (src/vm/piece_random.cpp). This scans the target's sources for that registration, assembles the
# .asm at build time, and bakes the bytecode into a generated registry so the routine ships in the
# binary with no runtime .asm file. Called explicitly because kirpich-lib is defined in this
# subdirectory, which the engine's own auto-scan (retropp_finalize_assets, top-level only) does not
# reach.
retropp_autoembed_routines(kirpich-lib)

# The DMG look is a custom post-process stage registered from src/render/dmg_mode.cpp by the path of
# its .hlsl, which lives in src/shaders/. This scans the target's sources for that registration,
# compiles the shader to this platform's GPU bytecode and bakes it into a generated registry, so it
# ships in the binary with no shader file beside it. Re-run CMake after adding a registration: the
# scan is a configure-time read.
retropp_autocompile_shaders(kirpich-lib)

# Port binary
#
# Declared as a program, the same line on every platform: an executable on macOS, Windows and Linux,
# and on Android the shared library SDL's activity loads, packaged as build-android/android/kirpich.apk
# with the install-kirpich and start-kirpich targets beside it (docs/engine/build.md § Android). The
# package is the bundle identifier, chosen once and never changed: on Android it names the directory
# the player's saves and extracted assets live in, /data/data/com.kirpich.kirpich/files/.
#
# The routine bake above generates a registry translation unit that nothing references. The engine
# anchors it with an undefined-symbol link option of its own, so an ordinary link keeps it and the
# baked routines ship in the binary. Symbol check: `nm` on the built executable (`build/Kirpich`, or
# `build/Kirpich.app/Contents/MacOS/Kirpich` on macOS) piped through `grep retropp_routine_` must
# not be empty.
retropp_add_program(kirpich PACKAGE com.kirpich.kirpich LABEL "Kirpich" SOURCES main.cpp)
target_link_libraries(kirpich PRIVATE kirpich-lib)
target_compile_features(kirpich PRIVATE cxx_std_20)
target_compile_definitions(kirpich PRIVATE KIRPICH_VERSION="${PROJECT_VERSION}")

# The name a player sees. The CMake target stays lowercase because that is what the build refers to
# everywhere; the artifact is a proper noun. Not on Android, where the activity loads the library by
# the target's name, libkirpich.so, and the launcher shows the label above.
if(NOT ANDROID)
    set_target_properties(kirpich PROPERTIES OUTPUT_NAME "Kirpich")
endif()

# ── A game, not a command-line program ────────────────────────────────────────
# Both desktop platforms decide what an executable IS from how it is built, and the default on each
# is "a terminal program". Double-clicked, a bare Mach-O is handed to Terminal.app, and a
# console-subsystem Windows binary is given a console window whether it wants one or not. Neither is
# anything to do with the game's own output — they happen before main runs.
if(APPLE)
    # An .app is what the Finder launches directly, what a signature and a notarization ticket
    # attach to, and what carries the identifier and version. The executable inside it keeps the
    # artifact name, so the bundle is Kirpich.app/Contents/MacOS/Kirpich.
    set_target_properties(kirpich PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_SOURCE_DIR}/cmake/KirpichBundleInfo.plist.in"
        MACOSX_BUNDLE_BUNDLE_NAME "Kirpich"
        MACOSX_BUNDLE_EXECUTABLE_NAME "Kirpich"
        # Chosen once and never changed: the player's saves and extracted assets are found under
        # this identity, and a notarization ticket is bound to it. Changing it strands both. It is
        # the Android package too (the program's declaration above), where it names the directory
        # those files live in.
        MACOSX_BUNDLE_GUI_IDENTIFIER "com.kirpich.kirpich"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_COPYRIGHT "GNU Affero General Public License v3.0")
elseif(WIN32)
    # WIN32_EXECUTABLE links against the windows subsystem, which is what stops the console window
    # from appearing. It normally also demands WinMain — but the engine defines SDL_MAIN_HANDLED and
    # calls SDL_SetMainReady() itself, so the game keeps a plain main() and the entry point is named
    # explicitly rather than pulling in SDL's main shim to bridge the two.
    set_target_properties(kirpich PROPERTIES WIN32_EXECUTABLE TRUE)
    if(MSVC)
        target_link_options(kirpich PRIVATE /ENTRY:mainCRTStartup)
    endif()
endif()

# ── The application's icon ────────────────────────────────────────────────────
# Made from app-icon/Kirpich.icon and app-icon/kirpich-icon.png by scripts/make-app-icons.sh, which runs on a Mac
# with Xcode; the build uses what it made and needs neither. Each platform takes it its own way:
#   macOS    Assets.car and Kirpich.icns in the bundle's Resources, named by the Info.plist's CFBundleIconName and
#            CFBundleIconFile (cmake/KirpichBundleInfo.plist.in)
#   Windows  the executable's first icon resource, which SDL gives the window and the taskbar
#   Linux    a picture baked into the binary and set on the window (src/main.cpp, assets/window_icon.h). The bake
#            scans the program's own sources, main.cpp alone, which register nothing else; it is not run over
#            kirpich-lib, whose graphics are the player's and must never be copied beside the binary.
#   Android  none yet: the engine's APK has no place for one
if(APPLE)
    set(kirpich_icon_resources
        "${CMAKE_SOURCE_DIR}/app-icon/macos/Assets.car"
        "${CMAKE_SOURCE_DIR}/app-icon/macos/Kirpich.icns")
    target_sources(kirpich PRIVATE ${kirpich_icon_resources})
    set_source_files_properties(${kirpich_icon_resources} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
elseif(WIN32)
    target_sources(kirpich PRIVATE "${CMAKE_SOURCE_DIR}/app-icon/windows/kirpich.rc")
elseif(KIRPICH_PLATFORM STREQUAL "linux")
    retropp_autoembed_assets(kirpich)
endif()

# The shipped binary carries only what it runs.
#
# The build type is already Release; these are the other two halves of a lean artifact — the linker
# drops what nothing reaches, and the symbol table nobody needs at runtime comes off. A Debug build
# keeps all of it: this is what ships, not what is debugged.
#
# It has to coexist with the routine bake above, and does. Each generated registry is anchored by an
# extern "C" symbol the engine names undefined at link time, so the anchor is a root the dead strip
# keeps, and it is a global symbol that `strip -x` does not touch. The checks are the ones that were
# already there: the same `nm` check as above must not be empty, and tests/test_embedded_routines is
# the guard that the routines still register.
#
# MSVC is left alone — its Release link already drops unreferenced code (/OPT:REF /OPT:ICF) and puts
# symbols in a separate .pdb rather than in the executable. So is Android, where the program's
# declaration makes the library lean itself: no debug information in Release, an export list of the
# names SDL's activity resolves, and a strip of everything else.
if(NOT MSVC AND NOT ANDROID)
    if(APPLE)
        # ld64 reaches unreferenced code without per-function sections; the other linkers need to be
        # given the granularity first, which is why the flag pair below is compiled into the library.
        target_link_options(kirpich PRIVATE $<$<NOT:$<CONFIG:Debug>>:-Wl,-dead_strip>)
    else()
        target_compile_options(kirpich-lib PRIVATE
            $<$<NOT:$<CONFIG:Debug>>:-ffunction-sections>
            $<$<NOT:$<CONFIG:Debug>>:-fdata-sections>)
        target_compile_options(kirpich PRIVATE
            $<$<NOT:$<CONFIG:Debug>>:-ffunction-sections>
            $<$<NOT:$<CONFIG:Debug>>:-fdata-sections>)
        target_link_options(kirpich PRIVATE $<$<NOT:$<CONFIG:Debug>>:-Wl,--gc-sections>)
    endif()

    # Apple's -x keeps the global symbols and drops the local ones, which is what leaves the routine
    # anchors in place; elsewhere an executable's whole symbol table goes.
    if(CMAKE_STRIP AND NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
        if(APPLE)
            set(kirpich_strip_options -x)
        else()
            set(kirpich_strip_options "")
        endif()
        add_custom_command(TARGET kirpich POST_BUILD
            COMMAND "${CMAKE_STRIP}" ${kirpich_strip_options} "$<TARGET_FILE:kirpich>"
            COMMENT "Stripping symbols from the shipped binary")
    endif()
endif()

# Sign the bundle, last, after everything that modifies it.
#
# Apple silicon will not run an unsigned binary at all, so the linker ad-hoc signs every build. The
# strip above edits the binary afterwards, which invalidates that signature — and a bundle's
# signature has to cover its Info.plist and seal its resources besides, which a linker signature over
# the executable alone never does. Left that way macOS calls the result damaged rather than
# unsigned, and refuses to open it at all: a broken signature is not something a player can wave
# past, where an absent one is.
#
# Ad-hoc means a signature with no identity behind it: enough to run, not enough for someone else's
# machine to trust a download. Signing for distribution replaces this and belongs to the release.
if(APPLE)
    add_custom_command(TARGET kirpich POST_BUILD
        COMMAND codesign --force --sign - "$<TARGET_BUNDLE_DIR:kirpich>"
        COMMAND codesign --verify --strict "$<TARGET_BUNDLE_DIR:kirpich>"
        COMMENT "Signing the app bundle")
endif()
