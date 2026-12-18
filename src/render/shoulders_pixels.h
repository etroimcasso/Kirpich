#pragma once

// The shoulders the big winner of a victory screen wears under a player's own icon, as pixels.
//
// The cartridge's big winner wears its head and its shoulders in one piece. A player's icon stands where the
// head is and covers the shoulders with it, so a picture of the shoulders alone is drawn under the icon
// (WinnerShoulders, render/two_player_names.h): Mario's and Luigi's, 16 x 8 each.
//
// Each is made from the bottom of the character's own face on the gameplay sheet extracted from the player's
// cartridge - the face the icon library offers (render/face_pixels.h) - so no picture of the cartridge's is in a
// source file. Only the pixels drawn over it are:
//
//   - rows 0-2 are the lightest shade;
//   - rows 3-7 are the face's rows 11-15, with the face's dark shade drawn in the light one;
//   - then every pixel the character's art below names takes that value.
//
// src/assets/winner_pictures.h writes the two pictures beside the extracted sheets whenever they are missing, and
// uploadTileAtlas loads them from there.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include <retropp/image.h>  // LoadedImage

#include "state/player_profile.h"  // ProfileIcon, kLightestShade, kTransparentPixel

namespace kirpich::render {

// Whose shoulders.
enum class Shoulders : std::uint8_t { MARIO, LUIGI };

inline constexpr int         kShouldersWidth  = 16;
inline constexpr int         kShouldersHeight = 8;
inline constexpr std::size_t kShouldersPixels = std::size_t{kShouldersWidth} * kShouldersHeight;

// A picture of the shoulders: one pixel a byte, row by row from the top left, each a shade from 0, the darkest,
// to kLightestShade, or kTransparentPixel.
using ShouldersPixels = std::array<std::uint8_t, kShouldersPixels>;

// The rows the face lends, and where they go.
inline constexpr int kShouldersFaceFirstRow = 11;
inline constexpr int kShouldersFromFaceRow  = 3;

// The pixels drawn over the face's rows, one string a row from kShouldersFromFaceRow down: '.' keeps the face's
// pixel, a digit is that shade.
using ShouldersArt = std::array<std::string_view, kShouldersHeight - kShouldersFromFaceRow>;

inline constexpr ShouldersArt kMarioShouldersArt{{
    ".33...0000...33.",
    "....222..222....",
    "......2222......",
    "..2..........2..",
    "..2..........2..",
}};

inline constexpr ShouldersArt kLuigiShouldersArt{{
    "..30...00...03..",
    "...2222222222...",
    ".00.22222222.00.",
    "0220..2222..0220",
    "...0.0....0.0...",
}};

// The shoulders made from `face`, the character's face as the icon library reads it.
[[nodiscard]] constexpr ShouldersPixels shouldersFromFace(const kirpich::ProfileIcon& face,
                                                          Shoulders who) noexcept {
    const ShouldersArt& art = who == Shoulders::MARIO ? kMarioShouldersArt : kLuigiShouldersArt;
    ShouldersPixels     out{};
    for (int y = 0; y < kShouldersHeight; ++y) {
        for (int x = 0; x < kShouldersWidth; ++x) {
            std::uint8_t pixel = kirpich::kLightestShade;
            if (y >= kShouldersFromFaceRow) {
                const int  faceRow = kShouldersFaceFirstRow + (y - kShouldersFromFaceRow);
                const char drawn   = art[static_cast<std::size_t>(y - kShouldersFromFaceRow)]
                                       [static_cast<std::size_t>(x)];
                const std::uint8_t lent =
                    face[static_cast<std::size_t>(faceRow * kirpich::kProfileIconSide + x)];
                pixel = drawn != '.' ? static_cast<std::uint8_t>(drawn - '0') : lent == 1 ? std::uint8_t{2} : lent;
            }
            out[static_cast<std::size_t>(y * kShouldersWidth + x)] = pixel;
        }
    }
    return out;
}

// The shoulders made from the character's face on a decoded gameplay sheet, or nothing when faceFromSheet finds
// no face there.
[[nodiscard]] std::optional<ShouldersPixels> shouldersFromSheet(const retropp::LoadedImage& sheet,
                                                                Shoulders who);

}  // namespace kirpich::render
