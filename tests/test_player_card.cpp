// A player's card and the two components made for it - behavioral tests over PlayerCard
// (src/render/components/player_card.h), BoxBorder (box_border.h) and RoleFace (role_face.h).
//
// Device-free: each is a pure function, and the atlas is a plain value with distinguishable handles.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include <kirpich/serial_role.h>

#include "render/components/box_border.h"
#include "render/components/glyphs.h"
#include "render/components/player_card.h"
#include "render/components/role_face.h"
#include "render/tile_atlas.h"
#include "two_player_test_support.h"  // standInProfile

namespace {

using kirpich::LinkedProfile;
using kirpich::SerialRole;
using kirpich::render::Glyphs;
using kirpich::render::IconSheet;
using kirpich::render::PlayerCard;
using kirpich::render::PlayerCardLayout;
using kirpich::render::Sprites;
using two_player_test::standInProfile;

constexpr std::uint8_t kRamp = 2;

const kirpich::render::TileAtlas kAtlas = [] {
    kirpich::render::TileAtlas atlas;
    atlas.gameplay                    = static_cast<retropp::AtlasId>(11);
    atlas.glyphExtras                 = static_cast<retropp::AtlasId>(12);
    atlas.palettes[kRamp].sprite0    = static_cast<retropp::PaletteId>(21);
    atlas.palettes[kRamp].fontSprite = static_cast<retropp::PaletteId>(22);
    atlas.palettes[kRamp].content    = static_cast<retropp::PaletteId>(23);
    return atlas;
}();

const IconSheet kSheet{.id = static_cast<retropp::AtlasId>(77), .uploaded = true};

constexpr PlayerCardLayout kAt{
    .iconX = 10, .iconY = 20, .textX = 40, .nameY = 21, .scoreY = 31, .recordY = 41, .valueEndX = 150};

Sprites card(const LinkedProfile& profile, SerialRole role = SerialRole::MASTER,
             const IconSheet& sheet = kSheet) {
    return PlayerCard("card", profile, role, sheet, kAt, kAtlas, kRamp);
}

std::optional<retropp::Sprite> named(const Sprites& sprites, std::string_view key) {
    const auto at = std::find_if(sprites.begin(), sprites.end(), [key](const retropp::Sprite& s) {
        return std::string_view{s.key.value} == key;
    });
    return at == sprites.end() ? std::nullopt : std::optional{*at};
}

// Whether every glyph of `run` is in `sprites`, where it stands.
bool drawn(const Sprites& sprites, const Sprites& run) {
    return !run.empty() && std::all_of(run.begin(), run.end(), [&sprites](const retropp::Sprite& want) {
        return std::any_of(sprites.begin(), sprites.end(), [&want](const retropp::Sprite& s) {
            return s.x == want.x && s.y == want.y && s.atlas == want.atlas && s.tile == want.tile;
        });
    });
}

}  // namespace

// Four bars along the inside of the box, the side ones between the other two.
TEST(PlayerCard, TheBorderIsFourBarsInsideTheBox) {
    const retropp::Rgba8 ink{.r = 8, .g = 24, .b = 32, .a = 255};
    const auto           bars = kirpich::render::BoxBorder("box", 10, 20, 60, 30, 2, ink);
    struct Want {
        std::string_view key;
        float            left, top, right, bottom;
    };
    constexpr std::array kWant{Want{"box-top", 10, 20, 70, 22}, Want{"box-bottom", 10, 48, 70, 50},
                               Want{"box-left", 10, 22, 12, 48}, Want{"box-right", 68, 22, 70, 48}};
    ASSERT_EQ(bars.size(), kWant.size());
    for (std::size_t i = 0; i < kWant.size(); ++i) {
        EXPECT_EQ(bars[i].key.value, kWant[i].key);
        for (const retropp::Point& p : bars[i].shape.points) {
            EXPECT_TRUE(p.x == kWant[i].left || p.x == kWant[i].right) << kWant[i].key << " x " << p.x;
            EXPECT_TRUE(p.y == kWant[i].top || p.y == kWant[i].bottom) << kWant[i].key << " y " << p.y;
        }
        ASSERT_EQ(bars[i].effects.size(), 1u);
        EXPECT_EQ(bars[i].effects[0].kind, retropp::ScreenSpaceEffectKind::ColorFill);
        EXPECT_EQ(bars[i].effects[0].fill, ink);
    }
}

// The name starts where the score's label does, and the score ends at one pixel whatever its length.
TEST(PlayerCard, TheScoreEndsAtTheSamePixelAtAnyLength) {
    const Sprites one = card(standInProfile("mario", 7));
    EXPECT_TRUE(drawn(one, Glyphs("mario", 40, 21, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(one, Glyphs("score", 40, 31, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(one, Glyphs("7", 142, 31, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(card(standInProfile("mario", 4'294'967'295)),
                      Glyphs("4294967295", 70, 31, 8, kAtlas, kRamp)));
}

// The third row is `won-lost` under the score's label, with the matches won and lost ending where the score
// does; a player who has played no match reads 0-0.
TEST(PlayerCard, TheRecordStandsUnderTheScore) {
    LinkedProfile profile = standInProfile("mario", 7);
    const Sprites none    = card(profile);
    EXPECT_TRUE(drawn(none, Glyphs("won-lost", 40, 41, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(none, Glyphs("0-0", 126, 41, 8, kAtlas, kRamp)));

    profile.figures.matchesWon  = 1'234;
    profile.figures.matchesLost = 56;
    EXPECT_TRUE(drawn(card(profile), Glyphs("1234-56", 94, 41, 8, kAtlas, kRamp)));
    EXPECT_EQ(kirpich::render::wonLostText(12, 7), "12-7");
    EXPECT_EQ(kirpich::render::wonLostText(0, 0), "0-0");
}

// A player with no username is `player` behind a question mark, whatever icon they have drawn.
TEST(PlayerCard, APlayerWithNoUsernameIsAQuestionMark) {
    LinkedProfile profile = standInProfile("x", 64);
    profile.name.reset();
    for (const bool edited : {false, true}) {
        profile.iconEdited = edited;
        const Sprites got  = card(profile);
        const auto    mark = named(got, "card-unnamed-tl");
        ASSERT_TRUE(mark.has_value());
        EXPECT_EQ(mark->x, 10);
        EXPECT_EQ(mark->y, 20);
        EXPECT_FALSE(named(got, "card-icon").has_value());
        EXPECT_FALSE(named(got, "card-face-tl").has_value());
        EXPECT_TRUE(drawn(got, Glyphs("player", 40, 21, 8, kAtlas, kRamp)));
        EXPECT_TRUE(drawn(got, Glyphs("64", 134, 31, 8, kAtlas, kRamp))) << "the figure is shown all the same";
    }
}

// A named player who has drawn no icon has the face of the role they take.
TEST(PlayerCard, ANamedPlayerWithNoIconHasTheFaceOfTheirRole) {
    LinkedProfile profile = standInProfile("x", 0);
    profile.iconEdited    = false;
    for (const SerialRole role : {SerialRole::MASTER, SerialRole::SLAVE}) {
        const Sprites got = card(profile, role, IconSheet{});
        for (const retropp::Sprite& want :
             kirpich::render::RoleFace("card-face", role, 10, 20, kAtlas, kRamp)) {
            const auto quarter = named(got, want.key.value);
            ASSERT_TRUE(quarter.has_value()) << want.key.value;
            EXPECT_EQ(quarter->tile, want.tile);
            EXPECT_EQ(quarter->x, want.x);
            EXPECT_EQ(quarter->y, want.y);
        }
        EXPECT_FALSE(named(got, "card-icon").has_value());
    }
}

// A drawn icon is the one sprite over the sheet given.
TEST(PlayerCard, ADrawnIconIsReadFromTheSheet) {
    const Sprites got  = card(standInProfile("x", 0));
    const auto    icon = named(got, "card-icon");
    ASSERT_TRUE(icon.has_value());
    EXPECT_EQ(icon->atlas, kSheet.id);
    EXPECT_EQ(icon->x, 10);
    EXPECT_EQ(icon->y, 20);
    EXPECT_FALSE(named(got, "card-face-tl").has_value());
}

// Mario's two tiles for the master and Luigi's for the slave, each beside its mirror image.
TEST(PlayerCard, EachRoleHasItsOwnFace) {
    struct Face {
        SerialRole role;
        int        upper, lower;
    };
    for (const Face& face : {Face{SerialRole::MASTER, 0xAE, 0xAF}, Face{SerialRole::SLAVE, 0xC0, 0xC1}}) {
        const Sprites got = kirpich::render::RoleFace("f", face.role, 50, 60, kAtlas, kRamp);
        ASSERT_EQ(got.size(), 4u);
        struct Quarter {
            std::string_view key;
            int              x, y, tile;
            bool             flipX;
        };
        for (const Quarter& want :
             {Quarter{"f-tl", 50, 60, face.upper - 0x30, false}, Quarter{"f-tr", 58, 60, face.upper - 0x30, true},
              Quarter{"f-bl", 50, 68, face.lower - 0x30, false},
              Quarter{"f-br", 58, 68, face.lower - 0x30, true}}) {
            const auto quarter = named(got, want.key);
            ASSERT_TRUE(quarter.has_value()) << want.key;
            EXPECT_EQ(quarter->x, want.x);
            EXPECT_EQ(quarter->y, want.y);
            EXPECT_EQ(quarter->tile, want.tile);
            EXPECT_EQ(quarter->flipX, want.flipX);
            EXPECT_EQ(quarter->atlas, kAtlas.gameplay);
            EXPECT_EQ(quarter->palette, kAtlas.palettes[kRamp].sprite0);
        }
    }
}
