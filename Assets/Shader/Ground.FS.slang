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

layout(set = 2, binding = 0) Sampler2D textureArr[];

[shader("fragment")]
float4 main(FSInput vertIn) : SV_TARGET
{
    float2 uv = float2(0.0, saturate(vertIn.fragNormal.y * 0.5 + 0.5));
    float4 color = textureArr[pc.texture_default].Sample(uv);
    
    float3 camToFrag = normalize(scene.cameraPos.xyz - vertIn.wPos.xyz);

    float viewDotNormal = (dot(vertIn.fragNormal.xyz, camToFrag));
    color.xyz *= saturate((viewDotNormal + 1.0.rrr) / 2.0);
    return float4(color);
    //return float4(uv, 0.0, 1.0);
}
