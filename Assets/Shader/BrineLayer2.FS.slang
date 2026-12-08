import "Modules/PushConstants.md.slang"; // Push Constants
import "Modules/GpuBuffers.md.slang";

struct ViewProjection
{
    float4x4 view;
    float4x4 proj;
    float4 clearColor;
};

[[vk::binding(0, 0)]] ConstantBuffer<ViewProjection> viewProjection;

struct FSInput
{
    float4 pos : SV_Position;
    float4 wPos;
    float4 fragNormal;
    float2 fragTexCoord;
};

// HACK: So the brine effect reacts to lights
struct LightData
{
    float4 positionAndRange;
    float4 colorAndIntensity;
    float4 directionAndCos;
    float outerCos;
    uint32_t type;
    uint2 padding;
}

layout(set = 1, binding = 0) StructuredBuffer<LightData> lights;

// Middle layer (uv.y = 0.5): layer = 0.5, layerId = 1 of the shared brine model.
static const float LAYER_ID = 1.0;
static const float3 LAYER_OFFSET = float3(3.65, 1.55, 2.85);
static const float3 BASE_COLOR = float3(0.15, 0.27, 0.225);
static const float BASE_ALPHA = 0.46;
// 0.35 glint strength scaled by (1 - layer * 0.5).
static const float GLINT_STRENGTH = 0.35 * 0.75;
static const float3 GLINT_COLOR = float3(0.65, 0.92, 0.80);

static const float FLOW_DISTANCE = 2.5;
static const float DIRECTION_RATE = 0.1;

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

float valueNoise2D(float2 p)
{
    float2 i = floor(p);
    float2 f = frac(p);
    f = f * f * (3.0 - 2.0 * f);

    float n00 = hash12(i);
    float n10 = hash12(i + float2(1, 0));
    float n01 = hash12(i + float2(0, 1));
    float n11 = hash12(i + float2(1, 1));

    float x0 = lerp(n00, n10, f.x);
    float x1 = lerp(n01, n11, f.x);

    return lerp(x0, x1, f.y);
}

float valueNoise3D(float3 p)
{
    float3 i = floor(p);
    float3 f = frac(p);
    f = f * f * (3.0 - 2.0 * f);

    float n000 = hash13(i);
    float n100 = hash13(i + float3(1, 0, 0));
    float n010 = hash13(i + float3(0, 1, 0));
    float n110 = hash13(i + float3(1, 1, 0));
    float n001 = hash13(i + float3(0, 0, 1));
    float n101 = hash13(i + float3(1, 0, 1));
    float n011 = hash13(i + float3(0, 1, 1));
    float n111 = hash13(i + float3(1, 1, 1));

    float x00 = lerp(n000, n100, f.x);
    float x10 = lerp(n010, n110, f.x);
    float x01 = lerp(n001, n101, f.x);
    float x11 = lerp(n011, n111, f.x);

    float y0 = lerp(x00, x10, f.y);
    float y1 = lerp(x01, x11, f.y);

    return lerp(y0, y1, f.z);
}

// Fractal noise in [0, 1] built from four octaves of value noise. The 1 / 0.9375 normalisation is folded into the first amplitude.
float fbm(float3 p)
{
    float sum = 0.0;
    float amp = 0.5 / 0.9375;
    [unroll]
    for (int i = 0; i < 4; i++)
    {
        sum += amp * valueNoise3D(p.xyz);
        p = p * 2.03 + float3(17.1, 4.3, 9.7);
        amp *= 0.5;
    }
    return sum;
}

// Random unit direction for a direction "cell" (changes every cell).
float3 flowDir(float cell)
{
    float3 s = float3(LAYER_ID * 13.7 + cell * 0.731, LAYER_ID * 5.3 + cell * 1.37, LAYER_ID * 2.9 + cell * 2.11 + 4.0);
    return normalize(float3(hash13(s) * 2.0 - 1.0, hash13(s + 17.3) * 2.0 - 1.0, hash13(s + 31.9) * 2.0 - 1.0) + 1e-4);
}

[shader("fragment")]
float4 main(FSInput vertIn) : SV_TARGET
{
    //return float4(BASE_COLOR, BASE_ALPHA);

    // Two offset flows, each advancing along its own direction and resetting when its cell wraps.
    // Their weights sum to 1 and go to 0 at the wrap, so direction changes are seamless.
    // The offsets depend only on time, so both noise samples below share them.
    float tt = pc.time * DIRECTION_RATE;
    float ph1 = frac(tt);
    float ph2 = frac(tt + 0.5);
    float w1 = 1.0 - abs(2.0 * ph1 - 1.0);
    float w2 = 1.0 - w1;
    float3 o1 = flowDir(floor(tt)) * (ph1 * FLOW_DISTANCE);
    float3 o2 = flowDir(floor(tt + 0.5)) * (ph2 * FLOW_DISTANCE);

    float3 p = vertIn.wPos.xyz * 1.5 + LAYER_OFFSET;
    float3 q = p * 2.7 + 13.1;

    float n1 = w1 * fbm(p + o1) + w2 * fbm(p + o2);
    float n2 = w1 * fbm(q + o1) + w2 * fbm(q + o2);

    // Thicken the view at grazing angles.
    float3 normal = normalize(vertIn.fragNormal.xyz);
    float3 camToFrag = normalize(pc.cameraPos.xyz - vertIn.wPos.xyz);
    float facing = abs(dot(normal, camToFrag));
    float grazing = 1.0 - facing;
    grazing = grazing * grazing * grazing;

    float alpha = saturate(BASE_ALPHA * (0.6 + 0.7 * n1) + grazing * 0.35);

    float3 color = BASE_COLOR * (0.8 + 0.4 * n1);
    color += GLINT_COLOR * (smoothstep(0.68, 0.82, n2) * GLINT_STRENGTH);

    const float tintRange = max(pc.effectStrength, 0.0f);
    const float tintAmount = tintRange > 0.0f ? saturate(pow(length(pc.cameraPos.xyz - vertIn.wPos.xyz) / tintRange, 1.0)) : 0.0f;

    if (tintAmount < 1.0f)
    {
        float3 totalLighting = float3(0.0, 0.0, 0.0);

        for (int i = 0; i < pc.lightCount; i++)
        {
            LightData light = LoadElement<LightData>(pc.lightBuffer, i);

            float3 lightPos = light.positionAndRange.xyz;
            float3 lightColor = light.colorAndIntensity.xyz;

            float intensity = light.colorAndIntensity.w;
            float range = light.positionAndRange.w;

            float3 toLight = lightPos - vertIn.wPos.xyz;
            float distanceToLight = length(toLight);

            float3 L = toLight / max(distanceToLight, 0.0001);
            float3 N = normalize(vertIn.fragNormal.xyz);

            float coneAttenuation = 1.0;

            if (light.type == 1)
            {
                float theta = dot(light.directionAndCos.xyz, -L);

                coneAttenuation = smoothstep(
                    light.outerCos,
                    light.directionAndCos.w,
                    theta
                );
            }

            float diffuse = saturate(dot(N, L));

            float attenuation = saturate(
                1.0 - distanceToLight / max(range, 0.0001)
            );

            attenuation *= attenuation;

            float3 lighting = diffuse * lightColor * intensity * attenuation;

            totalLighting += lighting * coneAttenuation;
        }

        const float3 lighting = 0.1 + totalLighting;
        color.xyz *= lighting;

        color = lerp(color, viewProjection.clearColor.xyz, tintAmount);
    }
    else
    {
        color = viewProjection.clearColor.xyz;
    }

    return float4(saturate(color), alpha);
}
