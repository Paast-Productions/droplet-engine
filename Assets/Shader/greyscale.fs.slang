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
    // Basic shading calculations
    float3 color = texture[pc.texture_default].Sample(float2(vertIn.fragTexCoord.x, 1.0 - vertIn.fragTexCoord.y)).rgb;

    float3 greyscale = dot(color, float3(0.299, 0.587, 0.114));

    float3 camToFrag = normalize(scene.cameraPos.xyz - vertIn.wPos.xyz);

    float viewDotNormal = abs(dot(vertIn.fragNormal.xyz, camToFrag));
    greyscale *= saturate((viewDotNormal + 1.0.rrr) / 2.0);

    return float4(greyscale, 1.0);
}
