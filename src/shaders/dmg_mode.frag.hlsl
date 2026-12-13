// The DMG look: the original LCD's lag, its green, its contrast and its dot matrix, over the
// composited frame.
//
// The panel's state is retained and the optics are drawn on top of it, in that order: ghosting blends
// this frame with what the panel showed last tick and is what the stage retains, so a trail is never
// tinted twice and the grid never smears; the tint, the contrast and the grid are applied to the result
// and never retained. Each part is a parameter the game sets from its settings, and a part at zero is that part
// off. The grid reads the position inside a Game Boy pixel, which the renderer hands this stage only
// on its Output evaluation grid; on the Viewport grid every fragment is a cell's center and the mask
// is one everywhere.
//
// @retropp:history

cbuffer Params : register(b1, space3) {
    float  tintOn;            // 1 maps the picture onto the four greens below; 0 leaves its colors
    float  ghostPersistence;  // the share of last tick's picture in this one; 0 is no ghosting
    float  gridStrength;      // how dark the gaps between pixels are drawn; 0 is no grid
    float  contrast;          // the panel's bias: below 0 toward the lightest tone, above 0 toward the darkest
    float4 tintDarkest;       // the handheld's four greens, darkest first, as 0-1 color
    float4 tintDark;
    float4 tintLight;
    float4 tintLightest;
};

// How far into a Game Boy pixel the gap reaches, as a share of the pixel.
static const float kGridEdge = 0.15f;

float luminance(float3 c) { return dot(c, float3(0.299f, 0.587f, 0.114f)); }

// This frame blended with what the panel showed last tick.
float4 ghosted(float2 uv) {
    return lerp(sampleSource(uv), sampleHistory(uv), ghostPersistence);
}

// What the stage retains for the next tick: the panel's state, before the optics.
float4 history(float2 uv) { return ghosted(uv); }

// The four greens walked by luminance, piecewise-linear: 0 is the darkest, 1 the lightest, and each
// third of the range runs between two neighboring shades.
float3 greens(float l) {
    const float t = saturate(l) * 3.0f;
    if (t < 1.0f) return lerp(tintDarkest.rgb, tintDark.rgb, t);
    if (t < 2.0f) return lerp(tintDark.rgb, tintLight.rgb, t - 1.0f);
    return lerp(tintLight.rgb, tintLightest.rgb, t - 2.0f);
}

// The contrast wheel: the picture moved toward its lightest tone by -contrast, or toward its darkest by
// contrast. The tones are the handheld's lightest and darkest green while the tint is on, white and
// black otherwise. At 0 the picture is left as it is.
float3 biased(float3 c) {
    const float3 darkest  = tintOn > 0.5f ? tintDarkest.rgb : float3(0.0f, 0.0f, 0.0f);
    const float3 lightest = tintOn > 0.5f ? tintLightest.rgb : float3(1.0f, 1.0f, 1.0f);
    return contrast < 0.0f ? lerp(c, lightest, -contrast) : lerp(c, darkest, contrast);
}

// One minus the gap: 1 inside a pixel, falling to 1 - gridStrength at its edges.
float gridMask(float2 uv) {
    const float2 p = frac(uv * float2(uViewportW, uViewportH));
    const float  d = min(min(p.x, 1.0f - p.x), min(p.y, 1.0f - p.y));
    return 1.0f - gridStrength * (1.0f - smoothstep(0.0f, kGridEdge, d));
}

float4 main(float2 uv : TEXCOORD0) : SV_Target0 {
    float4 c = ghosted(uv);
    if (tintOn > 0.5f) c.rgb = greens(luminance(c.rgb));
    c.rgb = biased(c.rgb);
    c.rgb *= gridMask(uv);
    return c;
}
