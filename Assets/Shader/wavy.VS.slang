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
    float3 inpos = input.inPosition;
    float4 wPos = mul(scene.world, float4(inpos, 1.0));

    float4 pos = float4(inpos.x, inpos.y, inpos.z + 0.2 * cos(scene.time + wPos.x + wPos.z) * saturate(inpos.y), 1.0);
    output.wPos = mul(scene.world, pos);
    output.pos = mul(scene.proj, mul(scene.view,  output.wPos));
    output.fragTexCoord = input.inTexCoord;
    output.fragNormal = normalize(mul(scene.world, float4(input.inNormal, 0.0)));

    return output;
}