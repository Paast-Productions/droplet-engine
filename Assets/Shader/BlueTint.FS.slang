import "Modules/SceneData.md.slang";

struct MaterialPushConstants { uint texture_default; };
[[vk::push_constant]] MaterialPushConstants pc;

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
    float4 color = texture[pc.texture_default].Sample(float2(vertIn.fragTexCoord.x, 1.0 - vertIn.fragTexCoord.y));

    clip(color.w - 0.5);

    float3 camToFrag = normalize(scene.cameraPos.xyz - vertIn.wPos.xyz);

    float viewDotNormal = (dot(vertIn.fragNormal.xyz, camToFrag));
    color.xyz *= saturate((viewDotNormal + 1.0.rrr) / 2.0);

    float4 blueTintColour = lerp(color, scene.clearColor, saturate(length(scene.cameraPos.xyz - vertIn.wPos.xyz) / 50));

    return blueTintColour;
}
