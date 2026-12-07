<<<<<<<< HEAD:Assets/Shader/LightCel.FS.slang
import "Modules/PushConstants.md.slang";
import "Modules/GpuBuffers.md.slang";

struct FSInput 
{
    float4 pos : SV_Position;
    float4 wPos;
    float4 fragNormal;
    float2 fragTexCoord;
};
========
import "Modules/PushConstants.md.slang"; // Push Constants
>>>>>>>> game/dev:Assets/Shader/ParticleLit.FS.slang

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
    uint2 padding;
}

[shader("fragment")]
float4 main(FSInput input) : SV_TARGET
{
<<<<<<<< HEAD:Assets/Shader/LightCel.FS.slang
    float4 color = textureArr[pc.sampler].Sample(float2(vertIn.fragTexCoord.x, -vertIn.fragTexCoord.y)) * pc.color;
    
    clip(color.w - 0.5);

    const float effectStrength = pc.effectStrength;
========
    float4 color = textureArr[pc.sampler].Sample(input.uv) * input.color;
    const float3 N = normalize(input.normal);
>>>>>>>> game/dev:Assets/Shader/ParticleLit.FS.slang
    float3 totalLighting = float3(0.0, 0.0, 0.0);
    
    for (int i = 0; i < pc.lightCount; i++)
    {
<<<<<<<< HEAD:Assets/Shader/LightCel.FS.slang
        LightData light = LoadElement<LightData>(pc.lightBuffer, i);

========
        LightData light = lights[i];
>>>>>>>> game/dev:Assets/Shader/ParticleLit.FS.slang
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
<<<<<<<< HEAD:Assets/Shader/LightCel.FS.slang
        
        float diffuse = saturate(dot(N, L));
        if (effectStrength > 0.0)
        {
            float bandSize = 0.25 * effectStrength;
            float celDiffuse = min(round(diffuse / bandSize) * bandSize, 1.0);
            diffuse = lerp(diffuse, celDiffuse, effectStrength);
        }
        
        float attenuation = 1.0 / max(distanceToLight * distanceToLight, 0.01);
        
        float rangeFade = saturate(1.0 - distanceToLight / max(range, 0.0001));
        
        float3 lighting = diffuse * lightColor * intensity * attenuation * rangeFade; 
        
        totalLighting += lighting * coneAttenuation;
    }

    const float3 lighting = totalLighting;
    color.xyz *= lighting;

========
        float3 norm = normalize(N + normalize(toLight) * 0.5);

        float diffuse = saturate(dot(norm, L));
        float attenuation = saturate(1.0 - distanceToLight / max(range, 0.0001));
        attenuation *= attenuation;

        float3 lighting = diffuse * lightColor * intensity * attenuation;
        totalLighting += lighting * coneAttenuation;
    }

    color.xyz *= totalLighting;
>>>>>>>> game/dev:Assets/Shader/ParticleLit.FS.slang
    return color;
}