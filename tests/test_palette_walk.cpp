// The palette walk — behavioral tests over src/systems/palette_walk.h.
//
// Device-free. The walk is the Palette screen's selector law: the eighty ramps in order, then the
// present custom slots in slot order, with the end stops tests/test_palette_settings_screen.cpp
// asserts through the screen. These cases assert the law on its own surface, and that the screen's
// arrows still agree with it.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "render/palettes.h"
#include "state/custom_palettes.h"
#include "state/settings.h"
#include "systems/palette_settings_screen.h"
#include "systems/palette_walk.h"

namespace {

// Whether the palette walk can step `delta` from where the settings stand: its own answer, which the
// Palette screen's arrows must agree with.
bool walkCanStep(const kirpich::Settings& s, const kirpich::CustomPalettes* palettes, int delta) {
    return kirpich::systems::nextPaletteChoice(kirpich::systems::paletteChoiceOf(s, palettes), palettes, delta)
        .has_value();
}

using kirpich::CustomPalettes;
using kirpich::CustomPaletteSlot;
using kirpich::Settings;
using kirpich::render::ShadeRamp;
using kirpich::systems::PaletteChoice;

constexpr std::uint8_t kLastRamp = static_cast<std::uint8_t>(kirpich::render::kShadeRampCount - 1);

// Four distinct colors built from one base, so palettes built from different bases differ.
ShadeRamp rampFrom(std::uint8_t base) {
    const auto c = [base](std::uint8_t step) {
        return retropp::Rgba8{.r = static_cast<std::uint8_t>(base + step),
                              .g = static_cast<std::uint8_t>(base + step + 1),
                              .b = static_cast<std::uint8_t>(base + step + 2)};
    };
    return ShadeRamp{.darkest = c(0), .dark = c(10), .light = c(20), .lightest = c(30)};
}

// Slots 1, 4 and 7 present; the working palette is saved in none of them.
CustomPalettes seeded() {
    CustomPalettes p;
    p.working  = rampFrom(200);
    p.slots[0] = CustomPaletteSlot{.present = true, .shades = rampFrom(10)};
    p.slots[3] = CustomPaletteSlot{.present = true, .shades = rampFrom(40)};
    p.slots[6] = CustomPaletteSlot{.present = true, .shades = rampFrom(70)};
    return p;
}

PaletteChoice ramp(std::uint8_t r) { return PaletteChoice{.custom = false, .value = r}; }
PaletteChoice slot(std::uint8_t s) { return PaletteChoice{.custom = true, .value = s}; }

}  // namespace

// (1) Where the settings stand: the clamped ramp while the custom palette is not in use, the slot the
// working palette is saved in while it is, and nothing while it is in use and saved nowhere or with no
// palettes behind it.
TEST(PaletteWalk, PaletteChoiceOfTheSettings) {
    CustomPalettes p = seeded();

    EXPECT_EQ(kirpich::systems::paletteChoiceOf(Settings{.shadeRamp = 12}, &p), ramp(12));
    EXPECT_EQ(kirpich::systems::paletteChoiceOf(Settings{.shadeRamp = 200}, &p), ramp(kLastRamp));
    EXPECT_EQ(kirpich::systems::paletteChoiceOf(Settings{.shadeRamp = 12}, nullptr), ramp(12));

    const Settings custom{.shadeRamp = 12, .customPalette = true};
    EXPECT_EQ(kirpich::systems::paletteChoiceOf(custom, &p), std::nullopt)
        << "in use and saved in no slot is off the walk";
    EXPECT_EQ(kirpich::systems::paletteChoiceOf(custom, nullptr), std::nullopt);

    p.working = p.slots[3].shades;
    EXPECT_EQ(kirpich::systems::paletteChoiceOf(custom, &p), slot(4));
}

// (2) One step at a time with slots 1, 4 and 7 present: the ramps with the end stop at 0, the last
// ramp into slot 1, the present slots in order with the end stop after 7, back to the last ramp from
// slot 1, and from off the walk Left to the last ramp and Right to slot 1. With every slot empty, or
// no palettes at all, the last ramp is an end stop.
TEST(PaletteWalk, NextPaletteChoiceWalksTheRampsThenThePresentSlots) {
    using kirpich::systems::nextPaletteChoice;
    const CustomPalettes p = seeded();

    EXPECT_EQ(nextPaletteChoice(ramp(5), &p, +1), ramp(6));
    EXPECT_EQ(nextPaletteChoice(ramp(5), &p, -1), ramp(4));
    EXPECT_EQ(nextPaletteChoice(ramp(0), &p, -1), std::nullopt);
    EXPECT_EQ(nextPaletteChoice(ramp(kLastRamp), &p, +1), slot(1));
    EXPECT_EQ(nextPaletteChoice(slot(1), &p, +1), slot(4));
    EXPECT_EQ(nextPaletteChoice(slot(4), &p, +1), slot(7));
    EXPECT_EQ(nextPaletteChoice(slot(7), &p, +1), std::nullopt);
    EXPECT_EQ(nextPaletteChoice(slot(7), &p, -1), slot(4));
    EXPECT_EQ(nextPaletteChoice(slot(4), &p, -1), slot(1));
    EXPECT_EQ(nextPaletteChoice(slot(1), &p, -1), ramp(kLastRamp));
    EXPECT_EQ(nextPaletteChoice(std::nullopt, &p, -1), ramp(kLastRamp));
    EXPECT_EQ(nextPaletteChoice(std::nullopt, &p, +1), slot(1));

    const CustomPalettes empty;
    EXPECT_EQ(nextPaletteChoice(ramp(kLastRamp), &empty, +1), std::nullopt);
    EXPECT_EQ(nextPaletteChoice(std::nullopt, &empty, +1), std::nullopt);

    EXPECT_EQ(nextPaletteChoice(ramp(kLastRamp), nullptr, +1), std::nullopt);
    EXPECT_EQ(nextPaletteChoice(ramp(kLastRamp), nullptr, -1), ramp(kLastRamp - 1));
    EXPECT_EQ(nextPaletteChoice(std::nullopt, nullptr, +1), std::nullopt);
    EXPECT_EQ(nextPaletteChoice(std::nullopt, nullptr, -1), ramp(kLastRamp));
}

// (3) Colors find their stop: the first ramp holding them, a ramp over a slot holding the same colors,
// the first of two equal present slots, an empty slot never, and nothing for colors nobody holds. A
// ramp whose table entry carries mayBottomOutAtBlack still matches its colors without it.
TEST(PaletteWalk, ColorsFindTheFirstStopHoldingThem) {
    using kirpich::systems::paletteChoiceOfColors;
    CustomPalettes p = seeded();

    EXPECT_EQ(paletteChoiceOfColors(kirpich::render::kShadeRamps[9], &p), ramp(9));
    ASSERT_TRUE(kirpich::render::kShadeRamps[0].mayBottomOutAtBlack);
    EXPECT_EQ(paletteChoiceOfColors(kirpich::render::freshCustomPalette(), &p), ramp(0))
        << "the grayscale's four colors are ramp 0's, its flag aside";

    p.slots[2] = CustomPaletteSlot{.present = true, .shades = kirpich::render::kShadeRamps[9]};
    EXPECT_EQ(paletteChoiceOfColors(kirpich::render::kShadeRamps[9], &p), ramp(9))
        << "a ramp wins over a slot holding the same colors";

    p.slots[5] = CustomPaletteSlot{.present = true, .shades = rampFrom(40)};
    EXPECT_EQ(paletteChoiceOfColors(rampFrom(40), &p), slot(4)) << "the first of two equal slots";

    p.slots[8] = CustomPaletteSlot{.present = false, .shades = rampFrom(120)};
    EXPECT_EQ(paletteChoiceOfColors(rampFrom(120), &p), std::nullopt) << "an empty slot is no stop";
    EXPECT_EQ(paletteChoiceOfColors(rampFrom(40), nullptr), std::nullopt);
    EXPECT_EQ(paletteChoiceOfColors(rampFrom(150), &p), std::nullopt);
}

// (4) A stop's colors: a ramp's four from the table with the flag off whatever the table says, a
// slot's from the palettes, and the fresh palette for a slot number outside 1-99.
TEST(PaletteWalk, ColorsOfAStop) {
    using kirpich::systems::colorsOf;
    const CustomPalettes p = seeded();

    const ShadeRamp gray = colorsOf(ramp(0), p);
    EXPECT_EQ(gray.darkest, kirpich::render::kShadeRamps[0].darkest);
    EXPECT_EQ(gray.lightest, kirpich::render::kShadeRamps[0].lightest);
    EXPECT_FALSE(gray.mayBottomOutAtBlack);
    EXPECT_EQ(gray, kirpich::render::freshCustomPalette());

    EXPECT_EQ(colorsOf(ramp(200), p), colorsOf(ramp(kLastRamp), p)) << "a ramp past the table clamps";
    EXPECT_EQ(colorsOf(slot(4), p), rampFrom(40));
    EXPECT_EQ(colorsOf(slot(0), p), kirpich::render::freshCustomPalette());
    EXPECT_EQ(colorsOf(slot(100), p), kirpich::render::freshCustomPalette());
}

// (5) The Palette screen's arrows ask the same law. At every stop of the seeded walk, on a ramp, on
// each present slot and off the walk, in both directions, the walk moving is exactly what the screen
// says it can do.
TEST(PaletteWalk, ThePaletteScreenAgreesWithTheWalkAtEveryStop) {
    CustomPalettes p = seeded();

    const auto agree = [&p](const Settings& s, const char* where) {
        for (const int delta : {-1, +1}) {
            EXPECT_EQ(kirpich::systems::nextPaletteChoice(kirpich::systems::paletteChoiceOf(s, &p),
                                                          &p, delta)
                          .has_value(),
                      walkCanStep(s, &p, delta))
                << where << " delta " << delta;
        }
    };

    for (std::uint8_t r = 0; r <= kLastRamp; ++r) {
        agree(Settings{.shadeRamp = r}, "ramp");
    }
    for (const std::size_t s : {std::size_t{1}, std::size_t{4}, std::size_t{7}}) {
        p.working = p.slots[s - 1].shades;
        agree(Settings{.shadeRamp = 3, .customPalette = true}, "slot");
    }
    p.working = rampFrom(200);
    agree(Settings{.shadeRamp = 3, .customPalette = true}, "off the walk");
}

// (6) Two stops are equal when they are the same kind and the same number, and a ramp is never a slot.
TEST(PaletteWalk, PaletteChoiceEquality) {
    EXPECT_EQ(ramp(4), ramp(4));
    EXPECT_NE(ramp(4), slot(4));
    EXPECT_NE(slot(4), slot(5));
    EXPECT_EQ(PaletteChoice{}, ramp(0));
}

// (7) How a stop reads: a ramp as its number counted from one, a slot as `C` and two digits, and
// nothing as `C` alone.
TEST(PaletteWalk, AStopReadsAsItsNumber) {
    EXPECT_EQ(kirpich::systems::paletteChoiceText(ramp(0)), "1");
    EXPECT_EQ(kirpich::systems::paletteChoiceText(ramp(9)), "10");
    EXPECT_EQ(kirpich::systems::paletteChoiceText(ramp(kLastRamp)), "80");
    EXPECT_EQ(kirpich::systems::paletteChoiceText(slot(1)), "C01");
    EXPECT_EQ(kirpich::systems::paletteChoiceText(slot(47)), "C47");
    EXPECT_EQ(kirpich::systems::paletteChoiceText(slot(99)), "C99");
    EXPECT_EQ(kirpich::systems::paletteChoiceText(std::nullopt), "C");
}

// (8) Where the settings stand as the Palette screen's selector reads them: a ramp at its own place, each present
// slot after the ramps in slot order, and colors on no stop at a place of their own between the last ramp and the
// first slot. At every stop, with slots, with none and with no palettes, the selector's arrows - a left one past
// the first place, a right one before the last - stand exactly where the walk can step.
TEST(PaletteWalk, TheWalksPlaceIsWhereTheSelectorsArrowsStand) {
    using kirpich::systems::PaletteWalkPlace;
    using kirpich::systems::paletteWalkPlace;
    constexpr int  kRamps  = static_cast<int>(kirpich::render::kShadeRampCount);
    CustomPalettes p       = seeded();
    const Settings offWalk = Settings{.shadeRamp = 3, .customPalette = true};

    EXPECT_EQ(paletteWalkPlace(Settings{.shadeRamp = 0}, &p), (PaletteWalkPlace{.index = 0, .count = kRamps + 3}));
    EXPECT_EQ(paletteWalkPlace(Settings{.shadeRamp = 12}, &p), (PaletteWalkPlace{.index = 12, .count = kRamps + 3}));
    p.working = p.slots[3].shades;
    EXPECT_EQ(paletteWalkPlace(offWalk, &p), (PaletteWalkPlace{.index = kRamps + 1, .count = kRamps + 3}))
        << "slot 4 is the second present slot";
    p.working = rampFrom(200);
    EXPECT_EQ(paletteWalkPlace(offWalk, &p), (PaletteWalkPlace{.index = kRamps, .count = kRamps + 4}))
        << "colors on no stop take a place before the first slot";
    EXPECT_EQ(paletteWalkPlace(Settings{.shadeRamp = 12}, nullptr), (PaletteWalkPlace{.index = 12, .count = kRamps}));

    const auto agree = [](const Settings& s, const CustomPalettes* palettes, const char* where) {
        const PaletteWalkPlace place = paletteWalkPlace(s, palettes);
        EXPECT_EQ(place.index > 0, walkCanStep(s, palettes, -1)) << where << " left";
        EXPECT_EQ(place.index < place.count - 1, walkCanStep(s, palettes, +1)) << where << " right";
    };
    const CustomPalettes empty;
    for (const CustomPalettes* palettes :
         {static_cast<const CustomPalettes*>(&p), &empty, static_cast<const CustomPalettes*>(nullptr)}) {
        for (std::uint8_t r = 0; r <= kLastRamp; ++r) {
            agree(Settings{.shadeRamp = r}, palettes, "ramp");
        }
        agree(offWalk, palettes, "off the walk");
    }
    for (const std::size_t s : {std::size_t{1}, std::size_t{4}, std::size_t{7}}) {
        p.working = p.slots[s - 1].shades;
        agree(offWalk, &p, "slot");
    }
}

// (9) The stop at a place is the stop whose place it is: every ramp and every present slot of the seeded walk
// reads back its own place, the off-walk place and a place past the last read nothing, and with no palettes the
// walk is the ramps alone.
TEST(PaletteWalk, TheStopAtAPlaceIsTheStopWhosePlaceItIs) {
    using kirpich::systems::paletteChoiceAtPlace;
    using kirpich::systems::paletteWalkPlace;
    constexpr int  kRamps  = static_cast<int>(kirpich::render::kShadeRampCount);
    CustomPalettes p       = seeded();
    const Settings offWalk = Settings{.shadeRamp = 3, .customPalette = true};

    for (std::uint8_t r = 0; r <= kLastRamp; ++r) {
        const Settings s{.shadeRamp = r};
        EXPECT_EQ(paletteChoiceAtPlace(s, &p, paletteWalkPlace(s, &p).index), ramp(r)) << "ramp " << int{r};
    }
    for (const std::uint8_t s : {std::uint8_t{1}, std::uint8_t{4}, std::uint8_t{7}}) {
        p.working = p.slots[s - 1].shades;
        EXPECT_EQ(paletteChoiceAtPlace(offWalk, &p, paletteWalkPlace(offWalk, &p).index), slot(s)) << "slot " << int{s};
    }

    p.working = rampFrom(200);
    EXPECT_EQ(paletteChoiceAtPlace(offWalk, &p, kRamps), std::nullopt) << "the off-walk place";
    EXPECT_EQ(paletteChoiceAtPlace(offWalk, &p, kRamps - 1), ramp(kLastRamp));
    EXPECT_EQ(paletteChoiceAtPlace(offWalk, &p, kRamps + 1), slot(1)) << "the first slot after the off-walk place";
    EXPECT_EQ(paletteChoiceAtPlace(offWalk, &p, kRamps + 3), slot(7));
    EXPECT_EQ(paletteChoiceAtPlace(offWalk, &p, kRamps + 4), std::nullopt) << "past the last place";

    EXPECT_EQ(paletteChoiceAtPlace(Settings{.shadeRamp = 3}, &p, kRamps), slot(1)) << "on the walk, no off-walk place";
    EXPECT_EQ(paletteChoiceAtPlace(Settings{.shadeRamp = 3}, nullptr, kRamps - 1), ramp(kLastRamp));
    EXPECT_EQ(paletteChoiceAtPlace(Settings{.shadeRamp = 3}, nullptr, kRamps), std::nullopt);
}

// (10) The place of a position: every ramp at its own place and every present slot after the ramps by its own
// number - two slots holding the same colors are two places - with no off-walk place while the position is a stop;
// and the stop at each place reads back that position. A step of the place's index lands where nextPaletteChoice
// lands, one stop or several.
TEST(PaletteWalk, ThePlaceOfAPosition) {
    using kirpich::systems::nextPaletteChoice;
    using kirpich::systems::paletteChoiceAtPlaceOf;
    using kirpich::systems::PaletteWalkPlace;
    using kirpich::systems::paletteWalkPlaceOf;
    constexpr int  kRamps = static_cast<int>(kirpich::render::kShadeRampCount);
    CustomPalettes p      = seeded();
    p.slots[6].shades     = p.slots[3].shades;  // slots 4 and 7 hold the same colors

    EXPECT_EQ(paletteWalkPlaceOf(ramp(0), &p), (PaletteWalkPlace{.index = 0, .count = kRamps + 3}));
    EXPECT_EQ(paletteWalkPlaceOf(ramp(kLastRamp), &p), (PaletteWalkPlace{.index = kRamps - 1, .count = kRamps + 3}));
    EXPECT_EQ(paletteWalkPlaceOf(slot(1), &p), (PaletteWalkPlace{.index = kRamps, .count = kRamps + 3}));
    EXPECT_EQ(paletteWalkPlaceOf(slot(4), &p).index, kRamps + 1);
    EXPECT_EQ(paletteWalkPlaceOf(slot(7), &p).index, kRamps + 2) << "the same colors, its own place";
    EXPECT_EQ(paletteWalkPlaceOf(ramp(12), nullptr), (PaletteWalkPlace{.index = 12, .count = kRamps}));

    std::vector<PaletteChoice> stops;
    for (std::uint8_t r = 0; r <= kLastRamp; ++r) {
        stops.push_back(ramp(r));
    }
    for (const std::uint8_t s : {std::uint8_t{1}, std::uint8_t{4}, std::uint8_t{7}}) {
        stops.push_back(slot(s));
    }
    for (const PaletteChoice& stop : stops) {
        const PaletteWalkPlace place = paletteWalkPlaceOf(stop, &p);
        EXPECT_EQ(paletteChoiceAtPlaceOf(false, &p, place.index), stop);
        for (const int delta : {-10, -1, +1, +10}) {
            std::optional<PaletteChoice> walked = stop;
            for (int i = 0; i < (delta < 0 ? -delta : delta); ++i) {
                if (const auto next = nextPaletteChoice(walked, &p, delta < 0 ? -1 : +1)) {
                    walked = next;
                }
            }
            const int index = std::clamp(place.index + delta, 0, place.count - 1);
            EXPECT_EQ(paletteChoiceAtPlaceOf(false, &p, index), walked)
                << kirpich::systems::paletteChoiceText(stop) << " by " << delta;
        }
    }
}

// (11) The `C` alone - nothing - takes the off-walk place between the last ramp and the first slot, after the last
// ramp when there is no slot; a step of its index lands where nextPaletteChoice from nothing lands, and the
// settings' forms agree with the position's.
TEST(PaletteWalk, TheCAloneTakesTheOffWalkPlace) {
    using kirpich::systems::nextPaletteChoice;
    using kirpich::systems::paletteChoiceAtPlace;
    using kirpich::systems::paletteChoiceAtPlaceOf;
    using kirpich::systems::PaletteWalkPlace;
    using kirpich::systems::paletteWalkPlace;
    using kirpich::systems::paletteWalkPlaceOf;
    constexpr int        kRamps = static_cast<int>(kirpich::render::kShadeRampCount);
    const CustomPalettes p      = seeded();
    const CustomPalettes empty;

    const PaletteWalkPlace off = paletteWalkPlaceOf(std::nullopt, &p);
    EXPECT_EQ(off, (PaletteWalkPlace{.index = kRamps, .count = kRamps + 4}));
    EXPECT_EQ(off, paletteWalkPlace(Settings{.customPalette = true}, &p)) << "the settings' form agrees";
    EXPECT_EQ(paletteChoiceAtPlaceOf(true, &p, off.index), std::nullopt);
    EXPECT_EQ(paletteChoiceAtPlaceOf(true, &p, off.index - 1), nextPaletteChoice(std::nullopt, &p, -1));
    EXPECT_EQ(paletteChoiceAtPlaceOf(true, &p, off.index + 1), nextPaletteChoice(std::nullopt, &p, +1));
    EXPECT_EQ(paletteChoiceAtPlaceOf(true, &p, off.index - 10), ramp(static_cast<std::uint8_t>(kLastRamp - 9)))
        << "ten back from the C";
    EXPECT_EQ(paletteChoiceAtPlaceOf(true, &p, off.count - 1), slot(7));
    EXPECT_EQ(paletteChoiceAtPlaceOf(true, &p, off.index - 1),
              paletteChoiceAtPlace(Settings{.customPalette = true}, &p, off.index - 1));

    EXPECT_EQ(paletteWalkPlaceOf(std::nullopt, &empty), (PaletteWalkPlace{.index = kRamps, .count = kRamps + 1}))
        << "after the last ramp when there is no slot";
    EXPECT_EQ(nextPaletteChoice(std::nullopt, &empty, +1), std::nullopt) << "so no right arrow, as the walk says";
}
