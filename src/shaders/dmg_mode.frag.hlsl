// The DMG look: the original LCD's lag, its pixels' shadow, its green, its contrast, its dot matrix and
// the room's light on an unlit panel, over the composited frame.
//
// The panel's state is retained and the optics are drawn on top of it, in that order: ghosting blends
// this frame with what the panel showed on the frame before - darkening quickly, lightening slowly, at
// one rate in game time whatever the display's refresh - and is what the stage retains, so a trail is
// never tinted twice and the grid never smears; the shadow, the tint, the contrast, the grid and the
// light are applied to the result and never retained. Each part is a parameter the game sets from its
// settings, and a part at zero is that part off. The grid and the
// light's grain read the position inside a Game Boy pixel, which the renderer hands this stage only on
// its Output evaluation grid; on the Viewport grid every fragment is a cell's center, the gap is
// nowhere and the grain falls back to one value per Game Boy pixel. The shadow and the light's falloff
// read whole pixels and show on both grids.
//
// @retropp:history

cbuffer Params : register(b1, space3) {
    float  tintOn;           // 1 maps the picture onto the four greens below; 0 leaves its colors
    float  ghostLightening;  // the share of the panel's last picture kept per tick where a pixel is lightening; 0 with ghostDarkening is no ghosting
    float  ghostDarkening;   // the share of it kept per tick where a pixel is darkening
    float  gridStrength;     // how far the gaps between pixels lighten toward the backing; 0 is no grid
    float  contrast;         // the panel's bias: below 0 toward the lightest tone, above 0 toward the darkest
    float  shadowStrength;   // how dark the shadow a pixel casts a pixel down and to the right is; 0 is no shadow
    float  lightFalloff;     // how much the room's light biases the lit corner light and the far corner dark; 0 is no light
    float  lightGrain;       // how strong the backing's fixed grain is; 0 is none
    float4 tintDarkest;      // the handheld's four greens, darkest first, as 0-1 color
    float4 tintDark;
    float4 tintLight;
    float4 tintLightest;
};

// How far into a Game Boy pixel the gap reaches, as a share of the pixel.
static const float kGridEdge = 0.15f;

float luminance(float3 c) { return dot(c, float3(0.299f, 0.587f, 0.114f)); }

// The tones the contrast, the grid and the light move toward: the handheld's lightest and darkest
// green while the tint is on, white and black otherwise.
float3 lightestTone() { return tintOn > 0.5f ? tintLightest.rgb : float3(1.0f, 1.0f, 1.0f); }
float3 darkestTone()  { return tintOn > 0.5f ? tintDarkest.rgb  : float3(0.0f, 0.0f, 0.0f); }

// A share kept per tick, as the share to keep over the time since the frame before. That is
// historySpan() ticks - about one at a display refreshing at the tick rate, a half at twice it - so a
// trail fades at one rate in game time on every display. A share of 0 keeps nothing over any time; it is
// answered apart because the first frame's span is 0, and 0 to the power 0 has no one value on a GPU.
float keptOver(float perTick) { return perTick > 0.0f ? pow(perTick, historySpan()) : 0.0f; }

// This frame blended with what the panel showed on the frame before. The liquid crystal darkens quickly
// and lightens slowly, so a pixel going darker keeps little of it and one going lighter keeps much.
float4 ghosted(float2 uv) {
    const float4 now  = sampleSource(uv);
    const float4 last = sampleHistory(uv);
    const float  kept = luminance(now.rgb) < luminance(last.rgb) ? ghostDarkening : ghostLightening;
    return lerp(now, last, keptOver(kept));
}

// What the stage retains for the next frame: the panel's state, before the optics.
float4 history(float2 uv) { return ghosted(uv); }

// The shadow the pixel one up and one to the left casts onto this one: the fragment darkened by that
// pixel's darkness, as the panel shows it. The top row and the left column have no caster - a
// neighbor outside the picture would read blank and darken the border - so they are left alone.
float3 shadowed(float3 c, float2 uv) {
    const float2 caster = uv - 1.0f / float2(uViewportW, uViewportH);
    if (caster.x < 0.0f || caster.y < 0.0f) return c;
    return c * (1.0f - shadowStrength * (1.0f - luminance(ghosted(caster).rgb)));
}

// The four greens walked by luminance, piecewise-linear: 0 is the darkest, 1 the lightest, and each
// third of the range runs between two neighboring shades.
float3 greens(float l) {
    const float t = saturate(l) * 3.0f;
    if (t < 1.0f) return lerp(tintDarkest.rgb, tintDark.rgb, t);
    if (t < 2.0f) return lerp(tintDark.rgb, tintLight.rgb, t - 1.0f);
    return lerp(tintLight.rgb, tintLightest.rgb, t - 2.0f);
}

// The picture moved toward its lightest tone by -amount, or toward its darkest by amount. At 0 it is
// left as it is. The contrast wheel is one call of this; the room's light is another.
float3 biased(float3 c, float amount) {
    return amount < 0.0f ? lerp(c, lightestTone(), -amount) : lerp(c, darkestTone(), amount);
}

// The dot matrix: the gaps between pixels show the panel's light backing, so a dark pixel's gap is
// lightened toward it by gridStrength and a light pixel's hardly at all. The gap is the outer
// kGridEdge of the pixel on each side, by a smoothstep.
float3 gridded(float3 c, float2 uv) {
    const float2 p   = frac(uv * float2(uViewportW, uViewportH));
    const float  d   = min(min(p.x, 1.0f - p.x), min(p.y, 1.0f - p.y));
    const float  gap = 1.0f - smoothstep(0.0f, kGridEdge, d);
    return lerp(c, lightestTone(), gridStrength * gap * (1.0f - luminance(c)));
}

// A fixed value, 0 to 1, for a pixel's integer coordinate: the backing's grain, the same on every
// frame and every platform, since it is integer arithmetic on the coordinate alone.
float grain(uint2 cell) {
    uint h = cell.x * 1664525u + cell.y * 1013904223u;
    h ^= h >> 16; h *= 0x7feb352du;
    h ^= h >> 15; h *= 0x846ca68bu;
    h ^= h >> 16;
    return float(h & 0xffffffu) / 16777216.0f;
}

// How many pixels the picture is composed at across and down, read from how far uv moves from one
// fragment to the next. On the Output grid that is the composed picture, several pixels to each Game
// Boy pixel; on the Viewport grid uv holds still inside a Game Boy pixel, and the answer is the
// viewport's own size. Taken in main, before any branch, so every fragment of a quad agrees.
float2 composedSize(float2 uv) {
    const float2 stride = abs(float2(ddx(uv.x), ddy(uv.y)));
    const float2 size   = float2(stride.x > 0.0f ? round(1.0f / stride.x) : uViewportW,
                                 stride.y > 0.0f ? round(1.0f / stride.y) : uViewportH);
    return max(size, float2(uViewportW, uViewportH));
}

// The room's light on a panel with no backlight: brighter and flatter toward the top-left corner,
// dimmer toward the bottom-right, and the backing's grain over it all, one value per composed pixel.
float3 lit(float3 c, float2 uv, float2 composed) {
    const float across = (uv.x + uv.y) * 0.5f;
    float3 l = biased(c, lightFalloff * (across - 0.5f));
    const uint2 speck = uint2(floor(uv * composed));
    return l * (1.0f + lightGrain * (grain(speck) - 0.5f));
}

float4 main(float2 uv : TEXCOORD0) : SV_Target0 {
    const float2 composed = composedSize(uv);
    float4 c = ghosted(uv);
    c.rgb = shadowed(c.rgb, uv);
    if (tintOn > 0.5f) c.rgb = greens(luminance(c.rgb));
    c.rgb = biased(c.rgb, contrast);
    c.rgb = gridded(c.rgb, uv);
    c.rgb = lit(c.rgb, uv, composed);
    return c;
}
