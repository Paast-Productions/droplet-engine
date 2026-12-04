import "Modules/SceneData.md.slang";

struct VSInput 
{
    float3 inPosition;
    float3 inNormal;
    float2 inTexCoord;
};

struct VSOutput
{
    float4 pos : SV_Position;
    float4 wPos;
    float4 fragNormal;
    float2 fragTexCoord;
};

[shader("vertex")]
VSOutput main(VSInput input) 
{
    VSOutput output;
    float4 pos = float4(input.inPosition.xyz, 1.0);
    output.wPos = mul(scene.world, pos);
    output.pos = mul(scene.proj, mul(scene.view, output.wPos));
    output.fragNormal = normalize(mul(scene.world, float4(input.inNormal, 0.0)));
    output.fragTexCoord = input.inTexCoord;
    return output;
}