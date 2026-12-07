import "Modules/PushConstants.md.slang"; // Push Constants
import "Modules/View.md.slang"; // the view's camera, time and lights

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
    const float scroll = camera.time * pc.effectStrength;
    const float2 uv = float2(vertIn.fragTexCoord.x + scroll, 1.0 - vertIn.fragTexCoord.y + scroll);
    float4 color = texture[pc.sampler].Sample(uv).rgba * pc.color;

    clip(color.w - 0.5);

    float3 camToFrag = normalize(camera.position.xyz - vertIn.wPos.xyz);

    float viewDotNormal = abs(dot(vertIn.fragNormal.xyz, camToFrag));
    color.xyz *= saturate((viewDotNormal + 1.0.rrr) / 2.0);
    return float4(color);
}