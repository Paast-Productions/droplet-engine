import "Modules/PushConstants.md.slang";
import "Modules/GpuBuffers.md.slang";
import "Modules/View.md.slang"; // the view's camera, time and lights

struct FSInput 
{
    float4 pos : SV_Position;
    float4 wPos;
    float4 fragNormal;
    float2 fragTexCoord;
};

layout(set = 2, binding = 0) Sampler2D textureArr[];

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
float4 main(FSInput vertIn) : SV_TARGET
{
    float4 color = textureArr[pc.sampler].Sample(float2(vertIn.fragTexCoord.x, -vertIn.fragTexCoord.y)) * pc.color;
    
    clip(color.w - 0.5);

    const float effectStrength = pc.effectStrength;
    float3 totalLighting = float3(0.0, 0.0, 0.0);

    for (int i = 0; i < camera.lightCount; i++)
    {
        LightData light = LoadElement<LightData>(camera.lightBuffer, i);

        float3 lightPos = light.positionAndRange.xyz;
        float3 lightColor = light.colorAndIntensity.xyz;
        
        float intensity = light.colorAndIntensity.w;
        float range = light.positionAndRange.w;
        
        float3 toLight = lightPos - vertIn.wPos.xyz;
        float distanceToLight = length(toLight);
        
        float3 L = toLight / max(distanceToLight, 0.0001);
        float3 N = normalize(vertIn.fragNormal.xyz);

        float coneAttenuation = 1.0;

        if(light.type == 1)
        {
            float theta = dot(light.directionAndCos.xyz, -L);

            coneAttenuation = smoothstep(
                light.outerCos, 
                light.directionAndCos.w,
                theta
            );
        }
        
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

    return color;
}
