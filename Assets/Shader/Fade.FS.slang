import "Modules/PushConstants.md.slang";
import "Modules/View.md.slang";

struct FSInput
{
    float4 pos : SV_Position;
    float4 wPos;
    float4 fragNormal;
    float2 fragTexCoord;
};

layout(set = 2, binding = 0) Sampler2D texture[];

[shader("fragment")]
float4 main(FSInput vertIn) : SV_TARGET
{
    float2 uv = float2(
        vertIn.fragTexCoord.x,
        1.0 - vertIn.fragTexCoord.y
    );

    float3 color = texture[pc.sampler].Sample(uv).rgb;

    float fade = saturate(pc.effectStrength);

    float3 result = lerp(color, float3(0.0, 0.0, 0.0), fade);

    return float4(result, 1.0);
}