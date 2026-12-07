import "Modules/PushConstants.md.slang"; // Push Constants
import "Modules/GpuBuffers.md.slang"; // lights, through the storage buffer table (set 1)
import "Modules/View.md.slang"; // the view's camera, time and lights

layout(set = 2, binding = 0) Sampler2D textureArr[];

struct FSInput
{
    [[vk::location(0)]] float2 uv : TEXCOORD0;
    [[vk::location(1)]] float4 color : COLOR;
    [[vk::location(2)]] float3 worldPos : TEXCOORD2;
    [[vk::location(3)]] float3 normal : TEXCOORD3;
};

struct LightData
{
    float4 positionAndRange;
    float4 colorAndIntensity;
    float4 directionAndCos;
    float outerCos;
    uint32_t type;
    uint2 padding; // the C++ struct is 64 bytes
}

[shader("fragment")]
float4 main(FSInput input) : SV_TARGET
{
    float4 color = textureArr[pc.sampler].Sample(input.uv) * input.color;
    const float3 N = normalize(input.normal);
    float3 totalLighting = float3(0.0, 0.0, 0.0);
    
    for (int i = 0; i < camera.lightCount; i++)
    {
        LightData light = LoadElement<LightData>(camera.lightBuffer, i);
        float3 lightPos = light.positionAndRange.xyz;
        float3 lightColor = light.colorAndIntensity.xyz;
        float intensity = light.colorAndIntensity.w;
        float range = light.positionAndRange.w;
        float3 toLight = lightPos - input.worldPos;
        float distanceToLight = length(toLight);
        float3 L = toLight / max(distanceToLight, 0.0001);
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
        float3 norm = normalize(N + normalize(toLight) * 0.25);

        float diffuse = saturate(0.25 + saturate(dot(norm, L)));
        float attenuation = saturate(1.0 - distanceToLight / max(range, 0.0001));
        attenuation *= attenuation;

        float3 lighting = diffuse * lightColor * intensity * attenuation;
        totalLighting += lighting * coneAttenuation;
    }

    color.xyz *= lerp(float3(1.0), totalLighting, saturate(pc.effectStrength));
    return color * pc.color;
}