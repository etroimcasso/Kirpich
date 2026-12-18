#pragma once

// The shoulders the big winner of a victory screen wears under a player's own icon, as pixels.
//
// The cartridge's big winner wears its head and its shoulders in one piece. A player's icon stands where the
// head is and covers the shoulders with it, so a picture of the shoulders alone is drawn under the icon
// (WinnerShoulders, render/two_player_names.h): Mario's, Luigi's, and Luigi's while his arms are up, 16 x 8
// each. Mario wears his one picture in both poses.
//
// Each is made from the bottom of the character's own face on the gameplay sheet extracted from the player's
// cartridge - the face the icon library offers (render/face_pixels.h) - so no picture of the cartridge's is in a
// source file. Only the pixels drawn over it are. Each row of a picture's art names the face row it starts from,
// that row's dark shade drawn in the light one, or none, and then the pixels drawn over it.
//
// src/assets/winner_pictures.h writes the three pictures beside the extracted sheets whenever they are missing,
// and uploadTileAtlas loads them from there.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include <retropp/image.h>  // LoadedImage

#include "state/player_profile.h"  // ProfileIcon, kProfileIconSide, kTransparentPixel

namespace kirpich::render {

// Whose shoulders.
enum class Shoulders : std::uint8_t { MARIO, LUIGI };

// The pose they are worn in: the big winner standing, or jumping with its arms up.
enum class ShouldersPose : std::uint8_t { STANDING, ARMS_UP };

inline constexpr int         kShouldersWidth  = 16;
inline constexpr int         kShouldersHeight = 8;
inline constexpr std::size_t kShouldersPixels = std::size_t{kShouldersWidth} * kShouldersHeight;

// A picture of the shoulders: one pixel a byte, row by row from the top left, each a shade from 0, the darkest,
// to kLightestShade, or kTransparentPixel.
using ShouldersPixels = std::array<std::uint8_t, kShouldersPixels>;

// The face row a row of the picture starts from, or none: a row with no face row names every pixel in its art.
inline constexpr int kNoFaceRow = -1;

// One row of a picture: the face row it starts from, and the pixels drawn over it, one character a pixel: '.'
// keeps the face's pixel, a digit is that value - a shade, or 4 for kTransparentPixel.
struct ShouldersRow {
    int              faceRow = kNoFaceRow;
    std::string_view art;
};
static_assert(kirpich::kTransparentPixel == 4, "the art spells a transparent pixel as the digit 4");

using ShouldersArt = std::array<ShouldersRow, kShouldersHeight>;

// Mario's, in both poses: transparent above, then the face's rows 11, 13, 14 and 15.
inline constexpr ShouldersArt kMarioShouldersArt{{
    {.faceRow = kNoFaceRow, .art = "4444444444444444"},
    {.faceRow = kNoFaceRow, .art = "4444444444444444"},
    {.faceRow = kNoFaceRow, .art = "4444444444444444"},
    {.faceRow = kNoFaceRow, .art = "4444444444444444"},
    {.faceRow = 11, .art = "444...0000...444"},
    {.faceRow = 13, .art = "4.....2222.....4"},
    {.faceRow = 14, .art = "..2..........2.."},
    {.faceRow = 15, .art = "..2..........2.."},
}};

// Luigi's standing: the lightest shade above, then the face's rows 11 to 15.
inline constexpr ShouldersArt kLuigiShouldersArt{{
    {.faceRow = kNoFaceRow, .art = "3333333333333333"},
    {.faceRow = kNoFaceRow, .art = "3333333333333333"},
    {.faceRow = kNoFaceRow, .art = "3333333333333333"},
    {.faceRow = 11, .art = "..30...00...03.."},
    {.faceRow = 12, .art = "...2222222222..."},
    {.faceRow = 13, .art = ".00.22222222.00."},
    {.faceRow = 14, .art = "0220..2222..0220"},
    {.faceRow = 15, .art = "...0.0....0.0..."},
}};

// Luigi's with his arms up: the standing ones, but for the bottom row's two outer pixels, which are transparent.
inline constexpr ShouldersArt kLuigiArmsUpShouldersArt{{
    {.faceRow = kNoFaceRow, .art = "3333333333333333"},
    {.faceRow = kNoFaceRow, .art = "3333333333333333"},
    {.faceRow = kNoFaceRow, .art = "3333333333333333"},
    {.faceRow = 11, .art = "..30...00...03.."},
    {.faceRow = 12, .art = "...2222222222..."},
    {.faceRow = 13, .art = ".00.22222222.00."},
    {.faceRow = 14, .art = "0220..2222..0220"},
    {.faceRow = 15, .art = "4..0.0....0.0..4"},
}};

// Whether every row of `art` is a picture's width, starts from a row of the face or none, and keeps a pixel ('.')
// only where it has a face row, every other character a digit from 0 to 4.
[[nodiscard]] consteval bool shouldersArtIsWhole(const ShouldersArt& art) {
    for (const ShouldersRow& row : art) {
        if (row.art.size() != static_cast<std::size_t>(kShouldersWidth) ||
            row.faceRow >= kirpich::kProfileIconSide || row.faceRow < kNoFaceRow) {
            return false;
        }
        for (const char pixel : row.art) {
            const bool kept = pixel == '.';
            if ((kept && row.faceRow == kNoFaceRow) || (!kept && (pixel < '0' || pixel > '4'))) {
                return false;
            }
        }
    }
    return true;
}
static_assert(shouldersArtIsWhole(kMarioShouldersArt) && shouldersArtIsWhole(kLuigiShouldersArt) &&
              shouldersArtIsWhole(kLuigiArmsUpShouldersArt));

// The art of the picture `who` wears in `pose`.
[[nodiscard]] constexpr const ShouldersArt& shouldersArt(Shoulders who, ShouldersPose pose) noexcept {
    if (who == Shoulders::MARIO) {
        return kMarioShouldersArt;
    }
    return pose == ShouldersPose::ARMS_UP ? kLuigiArmsUpShouldersArt : kLuigiShouldersArt;
}

// The shoulders `who` wears in `pose`, made from `face`, the character's face as the icon library reads it.
[[nodiscard]] constexpr ShouldersPixels shouldersFromFace(const kirpich::ProfileIcon& face, Shoulders who,
                                                          ShouldersPose pose) noexcept {
    const ShouldersArt& art = shouldersArt(who, pose);
    ShouldersPixels     out{};
    for (std::size_t y = 0; y < art.size(); ++y) {
        const ShouldersRow& row = art[y];
        for (std::size_t x = 0; x < static_cast<std::size_t>(kShouldersWidth); ++x) {
            const char   drawn = row.art[x];
            std::uint8_t pixel = 0;
            if (drawn != '.') {
                pixel = static_cast<std::uint8_t>(drawn - '0');
            } else {
                const std::uint8_t lent =
                    face[static_cast<std::size_t>(row.faceRow) * kirpich::kProfileIconSide + x];
                pixel = lent == 1 ? std::uint8_t{2} : lent;
            }
            out[y * static_cast<std::size_t>(kShouldersWidth) + x] = pixel;
        }
    }
    return out;
}

// The shoulders `who` wears in `pose`, made from the character's face on a decoded gameplay sheet, or nothing
// when faceFromSheet finds no face there.
[[nodiscard]] std::optional<ShouldersPixels> shouldersFromSheet(const retropp::LoadedImage& sheet, Shoulders who,
                                                                ShouldersPose pose);

}  // namespace kirpich::render
