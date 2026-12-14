#pragma once

// The colour ramps the game can be drawn in.
//
// The Game Boy draws everything through four shades. The port keeps that shape and only changes what
// the four shades ARE: a ramp is four colours, darkest first, and every palette the renderer uploads
// is built from one of them (src/render/tile_atlas.h). Nothing about the art changes - a tile still
// stores the same sample per pixel - so switching ramps recolours the whole game at once and cannot
// alter a single pixel's shape.
//
// Ramp 0 is the greyscale the hardware's own shades map to, and it is the default: a player who never
// opens the settings screen sees exactly what they saw before ramps existed.
//
// Darkest first is the port's order throughout, because the extractor's decode inverts (see
// docs/contracts/tile-graphics.md). Objects take the same ramp with its LAST entry made see-through,
// which is the hardware's rule - an object's lightest colour is transparency, not a shade - so a ramp
// contributes three visible colours to a sprite and all four to the background.

#include <array>
#include <cstddef>
#include <cstdint>

#include <retropp/palette.h>  // Rgba8

namespace kirpich::render {

// Four colours, darkest to lightest.
struct ShadeRamp {
    retropp::Rgba8 darkest{};
    retropp::Rgba8 dark{};
    retropp::Rgba8 light{};
    retropp::Rgba8 lightest{};

    // Whether this ramp is meant to bottom out at black.
    //
    // The darkest shade is what the field's walls, the panel's rules and every locked block are drawn
    // in, so it is most of what a player looks at; a ramp whose darkest shade is within a rounding
    // error of black looks like every other such ramp no matter what its other three shades do. Most
    // ramps here are designed that way on purpose and say so. The rest keep a real colour at the
    // bottom, and because that is the default, a ramp appended without a thought about it is held to
    // it — tests/test_settings_overlay.cpp checks every ramp against its own declaration.
    bool mayBottomOutAtBlack = false;

    friend constexpr bool operator==(const ShadeRamp&, const ShadeRamp&) = default;
};

// The ramps, in the order the settings screen numbers them: the screen shows 1 for the first.
inline constexpr std::array<ShadeRamp, 80> kShadeRamps{{
    // 1 - greyscale. The hardware's four shades as the port has always drawn them.
    {.darkest  = {.r =   0, .g =   0, .b =   0},
     .dark     = {.r =  85, .g =  85, .b =  85},
     .light    = {.r = 170, .g = 170, .b = 170},
     .lightest = {.r = 255, .g = 255, .b = 255},
     .mayBottomOutAtBlack = true},

    // 2 - the green of the original handheld's screen.
    {.darkest  = {.r =  15, .g =  56, .b =  15},
     .dark     = {.r =  48, .g =  98, .b =  48},
     .light    = {.r = 139, .g = 172, .b =  15},
     .lightest = {.r = 155, .g = 188, .b =  15}},

    // 3 - amber, the way an old monitor burned.
    {.darkest  = {.r =  26, .g =  13, .b =   0},
     .dark     = {.r = 107, .g =  56, .b =   0},
     .light    = {.r = 200, .g = 122, .b =  10},
     .lightest = {.r = 255, .g = 199, .b =  74},
     .mayBottomOutAtBlack = true},

    // 4 - dusk, a cold blue.
    {.darkest  = {.r =  11, .g =  16, .b =  38},
     .dark     = {.r =  42, .g =  58, .b = 107},
     .light    = {.r =  92, .g = 127, .b = 196},
     .lightest = {.r = 194, .g = 224, .b = 255},
     .mayBottomOutAtBlack = true},

    // 5 - brick, after the name this port carries.
    {.darkest  = {.r =  43, .g =  12, .b =  10},
     .dark     = {.r = 122, .g =  40, .b =  30},
     .light    = {.r = 192, .g =  91, .b =  60},
     .lightest = {.r = 242, .g = 201, .b = 168},
     .mayBottomOutAtBlack = true},

    // 6 - a plum ultraviolet.
    {.darkest  = {.r =  22, .g =   8, .b =  43},
     .dark     = {.r =  75, .g =  29, .b = 119},
     .light    = {.r = 155, .g =  83, .b = 196},
     .lightest = {.r = 232, .g = 198, .b = 247},
     .mayBottomOutAtBlack = true},

    // 7 - sea, a blue-green with a pale sand at the top.
    {.darkest  = {.r =   4, .g =  36, .b =  40},
     .dark     = {.r =  17, .g = 100, .b = 102},
     .light    = {.r =  63, .g = 178, .b = 161},
     .lightest = {.r = 228, .g = 247, .b = 218},
     .mayBottomOutAtBlack = true},

    // 8 - ink, a near-black blue under a cold white.
    {.darkest  = {.r =   8, .g =  10, .b =  16},
     .dark     = {.r =  44, .g =  51, .b =  68},
     .light    = {.r = 116, .g = 130, .b = 155},
     .lightest = {.r = 233, .g = 239, .b = 247},
     .mayBottomOutAtBlack = true},

    // 9 - cherry, a deep red rising to pink.
    {.darkest  = {.r =  43, .g =   5, .b =  18},
     .dark     = {.r = 122, .g =  15, .b =  46},
     .light    = {.r = 196, .g =  58, .b =  91},
     .lightest = {.r = 247, .g = 201, .b = 212},
     .mayBottomOutAtBlack = true},

    // 10 - moss, olive under a pale khaki.
    {.darkest  = {.r =  20, .g =  26, .b =  10},
     .dark     = {.r =  62, .g =  74, .b =  28},
     .light    = {.r = 126, .g = 143, .b =  60},
     .lightest = {.r = 216, .g = 224, .b = 168},
     .mayBottomOutAtBlack = true},

    // 11 - sepia, brown to cream.
    {.darkest  = {.r =  35, .g =  26, .b =  18},
     .dark     = {.r =  94, .g =  70, .b =  50},
     .light    = {.r = 169, .g = 138, .b =  99},
     .lightest = {.r = 240, .g = 226, .b = 200},
     .mayBottomOutAtBlack = true},

    // 12 - sunset, purple through red to a warm gold.
    {.darkest  = {.r =  42, .g =  16, .b =  56},
     .dark     = {.r = 122, .g =  42, .b =  92},
     .light    = {.r = 217, .g =  97, .b =  74},
     .lightest = {.r = 255, .g = 217, .b = 160},
     .mayBottomOutAtBlack = true},

    // 13 - ice, deep water under a pale cyan.
    {.darkest  = {.r =   6, .g =  30, .b =  46},
     .dark     = {.r =  23, .g =  84, .b = 119},
     .light    = {.r =  89, .g = 168, .b = 196},
     .lightest = {.r = 223, .g = 245, .b = 255},
     .mayBottomOutAtBlack = true},

    // 14 - forest, near-black green to a sunlit leaf.
    {.darkest  = {.r =   8, .g =  28, .b =  16},
     .dark     = {.r =  31, .g =  77, .b =  42},
     .light    = {.r =  84, .g = 150, .b =  79},
     .lightest = {.r = 203, .g = 232, .b = 166},
     .mayBottomOutAtBlack = true},

    // 15 - wine, a dark red with the colour drained out of the top.
    {.darkest  = {.r =  30, .g =  10, .b =  14},
     .dark     = {.r =  90, .g =  30, .b =  44},
     .light    = {.r = 158, .g =  90, .b =  98},
     .lightest = {.r = 228, .g = 207, .b = 203},
     .mayBottomOutAtBlack = true},

    // 16 - slate, cool greys with a blue cast.
    {.darkest  = {.r =  26, .g =  31, .b =  38},
     .dark     = {.r =  69, .g =  80, .b =  94},
     .light    = {.r = 138, .g = 152, .b = 168},
     .lightest = {.r = 221, .g = 228, .b = 236},
     .mayBottomOutAtBlack = true},

    // 17 - lime, an acid green over near-black.
    {.darkest  = {.r =  12, .g =  18, .b =   4},
     .dark     = {.r =  56, .g =  84, .b =  12},
     .light    = {.r = 134, .g = 196, .b =  28},
     .lightest = {.r = 230, .g = 255, .b = 138},
     .mayBottomOutAtBlack = true},

    // 18 - copper, dark metal to a bright tarnish.
    {.darkest  = {.r =  32, .g =  15, .b =   8},
     .dark     = {.r = 110, .g =  51, .b =  24},
     .light    = {.r = 194, .g = 107, .b =  46},
     .lightest = {.r = 248, .g = 210, .b = 154},
     .mayBottomOutAtBlack = true},

    // 19 - lavender, indigo under a pale lilac.
    {.darkest  = {.r =  28, .g =  22, .b =  52},
     .dark     = {.r =  74, .g =  66, .b = 128},
     .light    = {.r = 146, .g = 138, .b = 200},
     .lightest = {.r = 230, .g = 224, .b = 248},
     .mayBottomOutAtBlack = true},

    // 20 - mint, dark green-blue to a pale wash.
    {.darkest  = {.r =   7, .g =  34, .b =  30},
     .dark     = {.r =  29, .g =  94, .b =  80},
     .light    = {.r =  92, .g = 184, .b = 156},
     .lightest = {.r = 220, .g = 248, .b = 232},
     .mayBottomOutAtBlack = true},

    // 21 - magenta, a hot pink over deep purple.
    {.darkest  = {.r =  30, .g =   4, .b =  28},
     .dark     = {.r = 110, .g =  18, .b =  94},
     .light    = {.r = 200, .g =  64, .b = 166},
     .lightest = {.r = 250, .g = 207, .b = 238},
     .mayBottomOutAtBlack = true},

    // 22 - gold, dark bronze to a bright yellow.
    {.darkest  = {.r =  28, .g =  20, .b =   2},
     .dark     = {.r =  99, .g =  74, .b =  10},
     .light    = {.r = 198, .g = 158, .b =  30},
     .lightest = {.r = 252, .g = 236, .b = 158},
     .mayBottomOutAtBlack = true},

    // 23 - storm, a low-contrast blue-grey that barely separates.
    {.darkest  = {.r =  34, .g =  39, .b =  44},
     .dark     = {.r =  78, .g =  87, .b =  96},
     .light    = {.r = 126, .g = 137, .b = 148},
     .lightest = {.r = 180, .g = 190, .b = 200},
     .mayBottomOutAtBlack = true},

    // 24 - aurora, indigo through teal to a pale green.
    {.darkest  = {.r =  16, .g =  12, .b =  48},
     .dark     = {.r =  28, .g =  80, .b = 118},
     .light    = {.r =  62, .g = 174, .b = 160},
     .lightest = {.r = 214, .g = 246, .b = 196},
     .mayBottomOutAtBlack = true},

    // 25-32 are the colour schemes Windows 3.1 shipped in its Control Panel, named as it named them.
    // They are louder than the twenty-four above and that is the point - they were designed for a
    // 16-colour VGA palette by people with sixteen colours to spend, and several of them commit
    // entirely to one idea. The four shades are chosen to run dark to light like every other ramp, so
    // a scheme's character survives being reduced to a ramp even where its own screen used more.

    // 25 - hot dog stand, the one everybody remembers and nobody chose twice.
    {.darkest  = {.r =   0, .g =   0, .b =   0},
     .dark     = {.r = 255, .g =   0, .b =   0},
     .light    = {.r = 255, .g = 255, .b =   0},
     .lightest = {.r = 255, .g = 255, .b = 255},
     .mayBottomOutAtBlack = true},

    // 26 - bordeaux, a wine-dark purple rising to a dusty blush.
    {.darkest  = {.r =  43, .g =  10, .b =  30},
     .dark     = {.r = 122, .g =  18, .b =  71},
     .light    = {.r = 176, .g =  74, .b = 122},
     .lightest = {.r = 232, .g = 196, .b = 216},
     .mayBottomOutAtBlack = true},

    // 27 - emerald city, a saturated green with nothing muted about it.
    {.darkest  = {.r =   4, .g =  42, .b =  18},
     .dark     = {.r =  14, .g = 122, .b =  46},
     .light    = {.r =  53, .g = 194, .b =  92},
     .lightest = {.r = 207, .g = 240, .b = 212},
     .mayBottomOutAtBlack = true},

    // 28 - arizona, desert browns under the turquoise the scheme is remembered for.
    {.darkest  = {.r =  58, .g =  30, .b =  12},
     .dark     = {.r = 156, .g =  74, .b =  24},
     .light    = {.r = 216, .g = 154, .b =  76},
     .lightest = {.r = 127, .g = 224, .b = 212}},

    // 29 - fluorescent, magenta through cyan to acid. It does not blend and was never meant to.
    {.darkest  = {.r =  20, .g =   0, .b =  30},
     .dark     = {.r = 179, .g =   0, .b = 166},
     .light    = {.r =   0, .g = 229, .b = 208},
     .lightest = {.r = 234, .g = 255, .b = 107},
     .mayBottomOutAtBlack = true},

    // 30 - plasma power saver, black through magenta to a hot orange.
    {.darkest  = {.r =  16, .g =   0, .b =  16},
     .dark     = {.r = 110, .g =  11, .b =  82},
     .light    = {.r = 214, .g =  59, .b = 107},
     .lightest = {.r = 255, .g = 184, .b = 107},
     .mayBottomOutAtBlack = true},

    // 31 - pastel, the one ramp here that never goes near black: mauve to a warm white.
    {.darkest  = {.r = 110, .g =  90, .b = 120},
     .dark     = {.r = 169, .g = 143, .b = 196},
     .light    = {.r = 201, .g = 226, .b = 192},
     .lightest = {.r = 251, .g = 242, .b = 228}},

    // 32 - black leather jacket, near-black up to chrome.
    {.darkest  = {.r =   5, .g =   5, .b =  10},
     .dark     = {.r =  31, .g =  34, .b =  41},
     .light    = {.r =  94, .g = 101, .b = 112},
     .lightest = {.r = 198, .g = 203, .b = 210},
     .mayBottomOutAtBlack = true},

    // 33-48 carry a colour in their darkest shade: dark enough to stay the darkest of their four and
    // to let the other three read against it, but a colour rather than a near-black. They sit together
    // because they were authored together, not because position means anything - what holds each of
    // them to it is its own mayBottomOutAtBlack, which none of them sets.

    // 33 - deep teal.
    {.darkest  = {.r =  18, .g =  74, .b =  78},
     .dark     = {.r =  28, .g = 120, .b = 124},
     .light    = {.r =  86, .g = 180, .b = 170},
     .lightest = {.r = 198, .g = 240, .b = 228}},

    // 34 - burnt orange.
    {.darkest  = {.r =  92, .g =  38, .b =  12},
     .dark     = {.r = 156, .g =  72, .b =  20},
     .light    = {.r = 214, .g = 124, .b =  52},
     .lightest = {.r = 250, .g = 206, .b = 150}},

    // 35 - royal indigo.
    {.darkest  = {.r =  44, .g =  36, .b = 110},
     .dark     = {.r =  78, .g =  66, .b = 168},
     .light    = {.r = 130, .g = 120, .b = 214},
     .lightest = {.r = 214, .g = 210, .b = 246}},

    // 36 - moss.
    {.darkest  = {.r =  52, .g =  72, .b =  28},
     .dark     = {.r =  86, .g = 116, .b =  44},
     .light    = {.r = 140, .g = 172, .b =  84},
     .lightest = {.r = 218, .g = 232, .b = 180}},

    // 37 - wine.
    {.darkest  = {.r =  86, .g =  26, .b =  44},
     .dark     = {.r = 140, .g =  44, .b =  72},
     .light    = {.r = 196, .g =  90, .b = 120},
     .lightest = {.r = 240, .g = 196, .b = 208}},

    // 38 - cobalt.
    {.darkest  = {.r =  16, .g =  60, .b = 116},
     .dark     = {.r =  30, .g = 100, .b = 180},
     .light    = {.r =  92, .g = 152, .b = 222},
     .lightest = {.r = 200, .g = 226, .b = 250}},

    // 39 - rust.
    {.darkest  = {.r =  96, .g =  44, .b =  28},
     .dark     = {.r = 152, .g =  78, .b =  44},
     .light    = {.r = 206, .g = 130, .b =  88},
     .lightest = {.r = 244, .g = 206, .b = 180}},

    // 40 - violet dusk.
    {.darkest  = {.r =  72, .g =  40, .b =  96},
     .dark     = {.r = 116, .g =  70, .b = 150},
     .light    = {.r = 168, .g = 124, .b = 200},
     .lightest = {.r = 230, .g = 212, .b = 242}},

    // 41 - jade.
    {.darkest  = {.r =  20, .g =  80, .b =  56},
     .dark     = {.r =  36, .g = 126, .b =  90},
     .light    = {.r =  92, .g = 182, .b = 140},
     .lightest = {.r = 200, .g = 240, .b = 220}},

    // 42 - ember.
    {.darkest  = {.r = 104, .g =  32, .b =  20},
     .dark     = {.r = 168, .g =  60, .b =  28},
     .light    = {.r = 224, .g = 112, .b =  56},
     .lightest = {.r = 252, .g = 196, .b = 140}},

    // 43 - slate blue.
    {.darkest  = {.r =  48, .g =  62, .b =  92},
     .dark     = {.r =  82, .g = 102, .b = 142},
     .light    = {.r = 134, .g = 158, .b = 196},
     .lightest = {.r = 214, .g = 228, .b = 244}},

    // 44 - olive gold.
    {.darkest  = {.r =  78, .g =  62, .b =  16},
     .dark     = {.r = 128, .g = 102, .b =  28},
     .light    = {.r = 186, .g = 156, .b =  64},
     .lightest = {.r = 238, .g = 222, .b = 160}},

    // 45 - magenta dusk.
    {.darkest  = {.r =  94, .g =  28, .b =  72},
     .dark     = {.r = 146, .g =  50, .b = 116},
     .light    = {.r = 200, .g = 102, .b = 170},
     .lightest = {.r = 244, .g = 200, .b = 230}},

    // 46 - deep sea.
    {.darkest  = {.r =  14, .g =  52, .b =  84},
     .dark     = {.r =  24, .g =  92, .b = 132},
     .light    = {.r =  72, .g = 148, .b = 180},
     .lightest = {.r = 192, .g = 230, .b = 240}},

    // 47 - clay.
    {.darkest  = {.r = 100, .g =  60, .b =  48},
     .dark     = {.r = 150, .g = 100, .b =  80},
     .light    = {.r = 200, .g = 152, .b = 124},
     .lightest = {.r = 242, .g = 218, .b = 200}},

    // 48 - forest.
    {.darkest  = {.r =  26, .g =  72, .b =  34},
     .dark     = {.r =  52, .g = 106, .b =  58},
     .light    = {.r = 104, .g = 162, .b = 104},
     .lightest = {.r = 206, .g = 234, .b = 206}},

    // 49-64 keep their colour at the bottom too, and reach further for what the colour is: several
    // of them change hue across the ramp rather than lightening one, which the four shades have room
    // for and which the earlier ramps mostly do not do.

    // 49 - synthwave. deep violet through hot magenta to an electric sky.
    {.darkest  = {.r =  58, .g =  26, .b =  92},
     .dark     = {.r = 140, .g =  40, .b = 140},
     .light    = {.r = 232, .g =  80, .b = 160},
     .lightest = {.r = 150, .g = 246, .b = 255}},

    // 50 - verdigris. copper left out in the weather, brown turning green.
    {.darkest  = {.r =  74, .g =  52, .b =  30},
     .dark     = {.r =  96, .g = 116, .b =  72},
     .light    = {.r = 120, .g = 186, .b = 150},
     .lightest = {.r = 214, .g = 242, .b = 228}},

    // 51 - blood orange. a dark red rind opening to the fruit.
    {.darkest  = {.r =  88, .g =  24, .b =  36},
     .dark     = {.r = 166, .g =  52, .b =  32},
     .light    = {.r = 232, .g = 112, .b =  48},
     .lightest = {.r = 252, .g = 214, .b = 168}},

    // 52 - abyssal. deep water where the only light is made by what lives in it.
    {.darkest  = {.r =  16, .g =  58, .b =  66},
     .dark     = {.r =  24, .g = 100, .b = 110},
     .light    = {.r =  60, .g = 176, .b = 180},
     .lightest = {.r = 186, .g = 246, .b = 240}},

    // 53 - amethyst. crystal held up to a lamp.
    {.darkest  = {.r =  66, .g =  38, .b = 104},
     .dark     = {.r = 110, .g =  68, .b = 164},
     .light    = {.r = 162, .g = 122, .b = 214},
     .lightest = {.r = 226, .g = 210, .b = 246}},

    // 54 - marigold. deep gold to the petal's edge.
    {.darkest  = {.r =  84, .g =  54, .b =  14},
     .dark     = {.r = 140, .g =  98, .b =  22},
     .light    = {.r = 206, .g = 158, .b =  44},
     .lightest = {.r = 250, .g = 228, .b = 150}},

    // 55 - coral. a reef in shallow sun.
    {.darkest  = {.r = 104, .g =  40, .b =  52},
     .dark     = {.r = 170, .g =  72, .b =  80},
     .light    = {.r = 224, .g = 124, .b = 116},
     .lightest = {.r = 252, .g = 208, .b = 190}},

    // 56 - absinthe. herbal dark to a bright acid green.
    {.darkest  = {.r =  44, .g =  68, .b =  26},
     .dark     = {.r =  80, .g = 116, .b =  38},
     .light    = {.r = 140, .g = 186, .b =  70},
     .lightest = {.r = 224, .g = 242, .b = 170}},

    // 57 - tempest. storm light, slate cloud with the break behind it.
    {.darkest  = {.r =  38, .g =  54, .b =  82},
     .dark     = {.r =  76, .g =  96, .b = 124},
     .light    = {.r = 140, .g = 158, .b = 170},
     .lightest = {.r = 246, .g = 240, .b = 196}},

    // 58 - mulberry. stained fingers, dark berry to soft pink.
    {.darkest  = {.r =  78, .g =  30, .b =  66},
     .dark     = {.r = 128, .g =  54, .b = 110},
     .light    = {.r = 186, .g = 106, .b = 164},
     .lightest = {.r = 238, .g = 202, .b = 230}},

    // 59 - brass. tarnish to polish.
    {.darkest  = {.r =  82, .g =  66, .b =  34},
     .dark     = {.r = 132, .g = 110, .b =  58},
     .light    = {.r = 188, .g = 166, .b = 104},
     .lightest = {.r = 244, .g = 230, .b = 190}},

    // 60 - ultramarine. the expensive blue, ground and lifted.
    {.darkest  = {.r =  30, .g =  42, .b = 116},
     .dark     = {.r =  52, .g =  74, .b = 186},
     .light    = {.r = 104, .g = 132, .b = 228},
     .lightest = {.r = 200, .g = 216, .b = 250}},

    // 61 - lichen. stone that has been damp a long time.
    {.darkest  = {.r =  42, .g =  80, .b =  48},
     .dark     = {.r =  84, .g = 124, .b =  84},
     .light    = {.r = 140, .g = 174, .b = 132},
     .lightest = {.r = 222, .g = 238, .b = 214}},

    // 62 - oxblood. old leather to dust.
    {.darkest  = {.r =  92, .g =  34, .b =  30},
     .dark     = {.r = 146, .g =  60, .b =  50},
     .light    = {.r = 198, .g = 116, .b = 102},
     .lightest = {.r = 240, .g = 200, .b = 188}},

    // 63 - neon noir. a wet street under a sign that is still on.
    {.darkest  = {.r =  40, .g =  36, .b =  84},
     .dark     = {.r =  96, .g =  52, .b = 150},
     .light    = {.r = 196, .g =  86, .b = 196},
     .lightest = {.r = 206, .g = 236, .b = 252}},

    // 64 - sandstorm. ochre with the sun somewhere behind it.
    {.darkest  = {.r =  96, .g =  66, .b =  32},
     .dark     = {.r = 150, .g = 114, .b =  64},
     .light    = {.r = 204, .g = 172, .b = 124},
     .lightest = {.r = 246, .g = 232, .b = 204}},

    // 65-80 keep their colour at the bottom like the thirty-two before them, and most of them travel:
    // the ramp changes hue on the way up rather than lightening the one it started with, and two of
    // them end somewhere COOLER than they began, which no earlier ramp does.

    // 65 - peacock. deep blue through teal to a green-gold eye.
    {.darkest  = {.r =  14, .g =  44, .b =  96},
     .dark     = {.r =  16, .g =  96, .b = 122},
     .light    = {.r =  52, .g = 164, .b = 128},
     .lightest = {.r = 196, .g = 232, .b = 148}},

    // 66 - kingfisher. petrol blue, a cyan flash, and the orange chest at the top.
    {.darkest  = {.r =  10, .g =  58, .b =  84},
     .dark     = {.r =  18, .g = 112, .b = 148},
     .light    = {.r =  66, .g = 190, .b = 214},
     .lightest = {.r = 255, .g = 196, .b = 120}},

    // 67 - melon. the rind, then the flesh.
    {.darkest  = {.r =  36, .g =  90, .b =  42},
     .dark     = {.r = 108, .g = 158, .b =  74},
     .light    = {.r = 238, .g = 150, .b =  96},
     .lightest = {.r = 255, .g = 214, .b = 170}},

    // 68 - firefly. a blue-green night with a warm light in it.
    {.darkest  = {.r =  22, .g =  52, .b =  58},
     .dark     = {.r =  58, .g =  96, .b =  76},
     .light    = {.r = 150, .g = 172, .b =  88},
     .lightest = {.r = 255, .g = 242, .b = 150}},

    // 69 - rose gold. mauve metal up to champagne.
    {.darkest  = {.r =  98, .g =  56, .b =  62},
     .dark     = {.r = 152, .g =  96, .b = 100},
     .light    = {.r = 216, .g = 152, .b = 140},
     .lightest = {.r = 250, .g = 226, .b = 202}},

    // 70 - tidepool. wet violet rock, then the water and the foam standing on it.
    {.darkest  = {.r =  70, .g =  42, .b =  76},
     .dark     = {.r =  74, .g = 104, .b = 108},
     .light    = {.r = 104, .g = 178, .b = 152},
     .lightest = {.r = 210, .g = 244, .b = 222}},

    // 71 - poison. a murky purple turning a green nothing should drink.
    {.darkest  = {.r =  74, .g =  30, .b =  92},
     .dark     = {.r = 110, .g =  74, .b = 128},
     .light    = {.r = 140, .g = 180, .b =  92},
     .lightest = {.r = 216, .g = 246, .b = 128}},

    // 72 - bruise. violet through mauve to the yellow a week later.
    {.darkest  = {.r =  62, .g =  40, .b = 110},
     .dark     = {.r = 128, .g =  84, .b = 128},
     .light    = {.r = 190, .g = 148, .b = 110},
     .lightest = {.r = 240, .g = 226, .b = 148}},

    // 73 - harbor dawn. navy and grey steel under a vermilion sky.
    {.darkest  = {.r =  24, .g =  46, .b =  92},
     .dark     = {.r =  72, .g =  88, .b = 124},
     .light    = {.r = 150, .g = 128, .b = 132},
     .lightest = {.r = 252, .g = 176, .b = 130}},

    // 74 - raspberry. the fruit crushed into cream.
    {.darkest  = {.r = 122, .g =  16, .b =  58},
     .dark     = {.r = 178, .g =  48, .b =  92},
     .light    = {.r = 226, .g = 110, .b = 138},
     .lightest = {.r = 252, .g = 198, .b = 206}},

    // 75 - rooftops. terracotta fading into a pale sky - one of the two ramps that end cooler than
    // they start.
    {.darkest  = {.r = 126, .g =  50, .b =  34},
     .dark     = {.r = 188, .g = 100, .b =  70},
     .light    = {.r = 206, .g = 164, .b = 148},
     .lightest = {.r = 188, .g = 226, .b = 248}},

    // 76 - lagoon. deep teal water warming to a peach dawn.
    {.darkest  = {.r =  10, .g =  72, .b = 100},
     .dark     = {.r =  30, .g = 130, .b = 138},
     .light    = {.r = 120, .g = 194, .b = 176},
     .lightest = {.r = 255, .g = 216, .b = 186}},

    // 77 - cactus flower. dusty sage, then the bloom.
    {.darkest  = {.r =  60, .g =  94, .b =  62},
     .dark     = {.r = 110, .g = 134, .b =  96},
     .light    = {.r = 204, .g = 140, .b = 168},
     .lightest = {.r = 250, .g = 210, .b = 226}},

    // 78 - clover. a green with nothing muted about it that keeps its colour at the bottom, where
    // the emerald above goes black.
    {.darkest  = {.r =  20, .g = 104, .b =  44},
     .dark     = {.r =  56, .g = 150, .b =  70},
     .light    = {.r = 120, .g = 200, .b = 110},
     .lightest = {.r = 220, .g = 250, .b = 190}},

    // 79 - seafoam. the second ramp that never goes near dark at all: a soft aqua to keep the pastel
    // above company.
    {.darkest  = {.r =  70, .g = 122, .b = 108},
     .dark     = {.r = 122, .g = 172, .b = 152},
     .light    = {.r = 180, .g = 216, .b = 192},
     .lightest = {.r = 236, .g = 252, .b = 240}},

    // 80 - cornflower. a blue field under a butter-cream sky - the other ramp that crosses from cool
    // to warm.
    {.darkest  = {.r =  46, .g =  64, .b = 138},
     .dark     = {.r =  92, .g = 116, .b = 190},
     .light    = {.r = 158, .g = 176, .b = 224},
     .lightest = {.r = 252, .g = 244, .b = 210}},
}};

// How many ramps there are, and which one a build draws in until a player says otherwise.
inline constexpr std::size_t  kShadeRampCount   = kShadeRamps.size();
inline constexpr std::uint8_t kDefaultShadeRamp = 0;

// The ramp that is the original handheld's green, the second in the table. The DMG look's tint maps
// onto it (src/render/dmg_mode.h), and while the tint is drawn the frame draws through it
// (paletteIndexOf, src/state/settings.h).
inline constexpr std::uint8_t kDmgGreenRampIndex = 1;

// The two palette indices past the table, each a live set the atlas holds and changes in place
// (src/render/tile_atlas.h). kCustomRamp is the player's own custom palette. kRotationRamp is the
// palette a round is drawn through while the palette follows the level (src/systems/frame_palette.h).
// Every component that takes a `ramp` accepts both; kPaletteChoiceCount is the whole space a frame
// can draw through.
inline constexpr std::uint8_t kCustomRamp         = static_cast<std::uint8_t>(kShadeRampCount);
inline constexpr std::uint8_t kRotationRamp       = static_cast<std::uint8_t>(kShadeRampCount + 1);
inline constexpr std::size_t  kPaletteChoiceCount = kShadeRampCount + 2;

// The palette a custom slot starts from, and the custom set's colors until a player edits them: the
// default ramp's four shades. The flag is left off because it is the built-in table's own note about
// how a ramp was authored, and a custom palette is compared color for color without it.
[[nodiscard]] constexpr ShadeRamp freshCustomPalette() noexcept {
    const ShadeRamp& gray = kShadeRamps[kDefaultShadeRamp];
    return ShadeRamp{.darkest  = gray.darkest,
                     .dark     = gray.dark,
                     .light    = gray.light,
                     .lightest = gray.lightest};
}


// Bring a stored ramp number into the range this build offers, the same way the window scale is
// clamped: a file written by a build that offered more ramps costs the player that one value.
[[nodiscard]] constexpr std::uint8_t clampShadeRamp(int ramp) noexcept {
    if (ramp < 0) return 0;
    if (ramp >= static_cast<int>(kShadeRampCount)) {
        return static_cast<std::uint8_t>(kShadeRampCount - 1);
    }
    return static_cast<std::uint8_t>(ramp);
}

// The ramp's four colours in order, for anything that wants to show them rather than draw through
// them - the settings screen's preview reads them this way.
[[nodiscard]] constexpr std::array<retropp::Rgba8, 4> rampColours(std::uint8_t ramp) noexcept {
    const ShadeRamp& r = kShadeRamps[clampShadeRamp(ramp)];
    return {r.darkest, r.dark, r.light, r.lightest};
}

}  // namespace kirpich::render
