#pragma once

// A player's icon as a picture file: a 16 x 16 PNG any picture program opens. The icon editor's `export icon`
// writes one and its `import icon` reads one (render/screens/icon_editor/icon_editor.h).
//
// The file is named by what the platform's file dialog hands back (file_dialog.h): a filesystem path on the desktop,
// a content URI (content://…) on Android. It is read and written through SDL, which takes the name as UTF-8 and
// opens either.
//
// Written, it is an indexed PNG with five palette entries - the four shades as the greys of kIconFileGreys,
// darkest first, and a transparent fifth for kTransparentPixel - so a program shows it as it looks in the
// game's grayscale palette, and the game reads it back pixel for pixel.
//
// Read, any 16 x 16 PNG of these kinds becomes an icon by its colors: a pixel whose alpha is below 128 is
// transparent, and every other takes the shade whose grey is nearest its luminance (Rec. 601: 299 R + 587 G +
// 114 B over 1000).
//
//   paletted     read through its palette, with the palette's alphas
//   truecolor    read through its pixels, with or without alpha
//   grayscale    no palette and no alpha, so read by its bit depth: a 1-bit file is black and white, a 2-bit file
//                holds the four shades as its samples, darkest 0, as the game's own sheets do, a 4-bit file is
//                read in sixteenths, and an 8-bit file as greys of 0-255
//
// Not read, and so answered as no icon: a grayscale file with an alpha channel or with a transparent color
// (a tRNS chunk), whose transparency the engine's decoder does not carry, and a 16-bit grayscale file, which it
// does not decode.

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <vector>

#include "state/player_profile.h"  // ProfileIcon

namespace kirpich::assets {

// The greys an exported icon's four shades are saved as, darkest first: the shades spread evenly over 0-255,
// which is how a picture program shows a four-shade picture. They are not the winner pictures' greys
// (winner_pictures.h), which are the game's own.
inline constexpr std::uint8_t kIconFileGreys[] = {0, 85, 170, 255};

// The PNG for `icon`.
[[nodiscard]] std::vector<std::uint8_t> iconPng(const ProfileIcon& icon);

// The icon in `png`, or nothing when it is not a PNG, is not 16 x 16, is of a kind not read, or cannot be
// decoded.
[[nodiscard]] std::optional<ProfileIcon> iconFromPng(std::span<const std::uint8_t> png);

// `path` with `.png` on the end, unless it ends in `.png` already in any case or is a content URI, which is
// answered as it is: it names a document the picker has made already, and any other name is another document.
[[nodiscard]] std::filesystem::path withPngSuffix(std::filesystem::path path);

// Write `icon` as a PNG at `path`, as it is given, replacing what is there. Answers whether the whole file was
// written and closed; a failure is logged with the path and SDL's reason.
bool writeIconFile(const std::filesystem::path& path, const ProfileIcon& icon);

// Read the icon in the PNG at `path`, or nothing when the file cannot be read or holds no icon; a failure is
// logged with the path, and a file that cannot be read with SDL's reason.
[[nodiscard]] std::optional<ProfileIcon> readIconFile(const std::filesystem::path& path);

}  // namespace kirpich::assets
