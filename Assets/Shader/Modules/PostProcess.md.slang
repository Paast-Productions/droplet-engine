#language slang 2026

module post_process;

namespace PostProcess
{
// ============================================================================================
// TYPEDEFS
// ============================================================================================
    
public enum Effect 
{
    Grayscale,
    Contrast,
    Invert,
    Passthrough,
    BlurHorizontal,   // compute shader only (postprocess.cs.slang); amount: radius in pixels
    BlurVertical,     // compute shader only
    MeasureLuminance, // compute shader only (cMeasureLuminance)
    ApplyExposure,    // compute shader only (cApplyExposure); amount: target brightness relative to mid grey
    Noise,
    Crt,
    Fade
}

// parameters used for post-processing (update as needed)
public struct Parameters
{
    Effect effect;
    float amount;
    float time;
};

float hash12(float2 p)
{
    p = frac(p * 0.1031);
    p += dot(p, p.yx + 31.32);
    return frac((p.x + p.y) * 0.5);
}

float hash13(float3 p)
{
    p = frac(p * 0.1031);
    p += dot(p, p.zyx + 31.32);
    return frac((p.x + p.y) * p.z);
}

// ============================================================================================
// EFFECTS
// ============================================================================================

// remove chrominance and leave only the 'brightness' of the color
// TODO: account for different colour scales than sRGB
// url: https://www.johndcook.com/blog/2009/08/24/algorithms-convert-color-grayscale/
public float grayscale(float3 color)
{
    const float3 luminance = float3(0.2126, 0.7152, 0.0722);
    return dot(color, luminance);
}

// push contrasts from the 'center' by a factor of amount
public float3 contrast(float3 color, float amount)
{
    return saturate((color.rgb - 0.5) * amount + 0.5);
}

// invert colours
public float3 invert(float3 color) { return float3(1.0f - color);}

float noise(float2 pos, float evolve)
{
    // Loop the evolution (over a very long period of time).
    float loop = 100.0;
    float e = fract((evolve / loop)) * loop;

    // Pixelate pos
    float scale = 8.1846846432;
    pos = floor(pos * scale) / scale;

    float randScale = 167.46386343;
    float3 p = float3(pos.xy * randScale, e);

    return lerp(0.0, 0.7, hash13(p));
}

// the colour after a per-pixel effect selected in parameters; alpha is kept. Other effects pass through
public float4 apply(float4 color, float2 uv, Parameters parameters)
{
    switch (parameters.effect)
    {
        case Effect::Grayscale:
        {
            const float luminance = grayscale(color.rgb);

            return float4(luminance.xxx, color.a);
        }

        case Effect::Contrast:
        {
            const float3 contrasted = contrast(color.rgb, parameters.amount);

            return float4(contrasted, color.a);
        }

        // invert all colours
        case Effect::Invert:
        {
            return float4(invert(color.rgb), color.a);
        }

        case Effect::Noise:
        {
            uv *= float2(16.0, 9.0);
            
            float n = noise(uv, parameters.time);
            float3 noiseColor = float3(n, n, n);

            uv /= float2(16.0, 9.0);

            float3 result = lerp(
                color.rgb,
                noiseColor,
                saturate(parameters.amount)
            );

            return float4(result, color.a);
            return color;
        }

        case Effect::Crt:
        {
            return float4(crt(uv, color.rgb, parameters.time));
        }
        
        case Effect::Fade:
        {
            
            float fade = saturate(parameters.amount);

            float3 result = lerp(color.rgb, float3(0.0, 0.0, 0.0), fade);

            return float4(result, 1.0);
        }
        
        case Effect::Passthrough:
        default:
            return color;
    }
}

// Yoinked and modified from https://github.com/hanachiru/wt-crt-effect/blob/main/shaders/crt.hlsl
// CRT settings
static const float2 RESOLUTION = float2(1920.0 / 2.0, 1080.0 / 2.0); //Presumes resolution of the camera
static const float FISHEYE_STRENGTH = 0.02;     // Fisheye bulge. 0 = flat, ~0.5 = strong sphere
static const float ZOOM = 1.00;                 // Shrink to compensate for edge clipping (0.85-1.0). Higher = narrower bezel
static const float SCANLINE_STRENGTH = 0.40;    // Scanline intensity 0..1 (higher = more pronounced)
static const float SCANLINE_DENSITY = 0.8;      // Scanline density (smaller = thicker, more visible)
static const float SCANLINE_DRIFT = 0.02;       // Time-varying scanline frequency; makes the moire rings drift/breathe. 0 = static
static const float SCANLINE_DRIFT_SPEED = 0.02; // Speed of the breathing wobble. Lower = slower
static const float SATURATION = 1.0;           // Saturation. 1 = unchanged, >1 = more vivid
static const float MASK_STRENGTH = 0.00;        // Aperture-grille (RGB stripe) strength 0..1
static const float CHROMA_OFFSET = 0.0;      // Chromatic aberration (RGB shift)
static const float BLUR_AMOUNT = 0.50;          // Soft focus. 0 = sharp, 1 = fully blurred
static const float BLUR_RADIUS = 1.1;           // Blur kernel radius, in pixels
static const float VIGNETTE_POWER = 0.22;       // Vignette strength
static const float VIGNETTE_MIN = 0.70;         // Floor brightness at the edges (higher = brighter)
static const float FLICKER_AMOUNT = 0.01;       // Brightness flicker
static const float GRAIN_AMOUNT = 0.06;         // Film noise amount
static const float BLOOM_AMOUNT = 0.00;         // Phosphor glow (bleed)
static const float BRIGHTNESS = 1.10;           // Overall brightness compensation (offsets the losses above)
static const float SCREEN_GRAY = 0.05;          // Screen black level. 0 = pure black background, higher = grayer

static const float PI = 3.14159265;

// Radial fisheye distortion: reproduces the curved glass of a CRT.
// The center (r=0) is 1:1; the edges bulge more, so the surface appears
// to push toward the viewer.
float2 curveUV(float2 uv)
{
    float2 c = (uv * 2.0 - 1.0) / ZOOM; // 0..1 -> -1..1 (slightly pulled back)
    float r2 = dot(c, c);               // Squared distance from center
    c *= 1.0 + FISHEYE_STRENGTH * r2;   // Push outward more the farther out we are
    return c * 0.5 + 0.5;               // -1..1 -> 0..1
}

// Pseudo-random number (for noise and flicker).
float rand(float2 co)
{
    return frac(sin(dot(co, float2(12.9898, 78.233))) * 43758.5453);
}

// Saturation adjustment. Scales the difference from luma (gray) by s.
// s > 1 makes colors more vivid.
float3 applySaturation(float3 c, float s)
{
    float luma = dot(c, float3(0.299, 0.587, 0.114));
    return lerp(float3(luma, luma, luma), c, s);
}

// main Crt effect
float4 crt(float2 uv, float3 color, float time)
{
    // 1. Apply screen curvature (fisheye)
    float2 uv = curveUV(uv);

    // Regions pushed off-screen by the curvature become a black bezel
    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0)
        return float4(0.0, 0.0, 0.0, 1.0);

    // 2. Chromatic aberration — sample R/G/B with slight offsets
    float2 ca = (uv - 0.5) * CHROMA_OFFSET;

    float2 px = 1.0 / RESOLUTION;

    // 3. Soft focus — blend the sharp color with a 3x3 box blur so the text
    //    edges look slightly out of focus, like a real CRT
    float2 b = px * BLUR_RADIUS;
    float3 blur = 0.0;
    [unroll] for (int by = -1; by <= 1; by++)
        [unroll] for (int bx = -1; bx <= 1; bx++)
            blur += color;
    blur /= 9.0;
    color = lerp(color, blur, BLUR_AMOUNT);

    // 4. Phosphor glow (cheap bloom) — average 4 neighbors and add
    float3 glow = 0.0;
    glow += color.rgb;
    glow += color.rgb;
    glow += color.rgb;
    glow += color.rgb;
    color += (glow * 0.25) * BLOOM_AMOUNT;

    // 5. Boost saturation (lift it before scanlines/mask dull the colors)
    color = applySaturation(color, SATURATION);

    // 5b. Lift the black level so the screen background is gray, not pure
    //     black (0 -> SCREEN_GRAY, 1 -> 1). Done before scanlines/mask so the
    //     gray background still picks up their texture.
    color = SCREEN_GRAY + color * (1.0 - SCREEN_GRAY);

    // 6. Scanlines (horizontal light/dark bands) — pow tightens the dark
    //    bands so the lines stand out more. SCANLINE_DRIFT wobbles the
    //    frequency back and forth (sin), so the concentric moire rings (from
    //    the curved uv beating against the pixel grid) slowly drift and
    //    breathe over time.
    float density = SCANLINE_DENSITY * (1.0 + SCANLINE_DRIFT * sin(time * SCANLINE_DRIFT_SPEED));
    float scan = sin(uv.y * RESOLUTION.y * density * PI) * 0.5 + 0.5;
    scan = pow(scan, 2.2);
    color *= lerp(1.0, scan, SCANLINE_STRENGTH);

    // 7. Aperture grille — vertical RGB triad mask
    float m = fmod(floor(uv.x), 3.0);
    float3 mask = float3(1.0 - MASK_STRENGTH, 1.0 - MASK_STRENGTH, 1.0 - MASK_STRENGTH);
    if (m < 1.0) mask.r = 1.0;
    else if (m < 2.0) mask.g = 1.0;
    else mask.b = 1.0;
    color *= mask;

    // 8. Vignette — keep a brightness floor so edge text stays readable
    float2 vig = uv * (1.0 - uv.yx);
    float v = pow(saturate(vig.x * vig.y * 15.0), VIGNETTE_POWER);
    v = lerp(VIGNETTE_MIN, 1.0, v);
    color *= v;

    // 9. Brightness flicker (mimics power fluctuation)
    color *= 1.0 - FLICKER_AMOUNT * rand(float2(time, time));

    // 10. Film noise
    color += (rand(uv + frac(time)) - 0.5) * GRAIN_AMOUNT;

    // 11. Brightness compensation
    color *= BRIGHTNESS;

    return float4(saturate(color), 1.0);
}

}