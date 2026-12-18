import "Modules/PushConstants.md.slang"; // Push Constants
import "Modules/View.md.slang"; // the view's camera, time and lights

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

layout(set = 2, binding = 0) Sampler2D texture[];

[shader("fragment")]
float4 main(FSInput vertIn) : SV_TARGET
{
    float4 color = texture[pc.sampler].Sample(float2(vertIn.fragTexCoord.x, 1.0 - vertIn.fragTexCoord.y)) * pc.color;

    clip(color.w - 0.5);

    float3 camToFrag = normalize(camera.position.xyz - vertIn.wPos.xyz);

    float viewDotNormal = (dot(vertIn.fragNormal.xyz, camToFrag));
    color.xyz *= saturate((viewDotNormal + 1.0.rrr) / 2.0);

    const float tintRange = max(pc.effectStrength, 0.0f);
    const float tintAmount = tintRange > 0.0f;
        ? saturate(length(camera.position.xyz - vertIn.wPos.xyz) / tintRange)
        : 0.0f;
    float4 blueTintcolour = lerp(color, camera.clearColor * pc.color, tintAmount);

    return blueTintColour;
}
