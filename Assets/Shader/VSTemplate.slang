// Values that are quick to receive in the shader but have limited space, 128-256 bytes
// Most values are unused in this shader but are accessible
import "Modules/SceneData.md.slang";

//Definition of input values, must match binding description sent to rendering pipeline
struct VSInput 
{
    float3 inPosition;
    float3 inNormal;
    float2 inTexCoord;
};

//Definition of output values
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

    //Basic world view projection multiplication
    float4 pos = float4(input.inPosition.xyz, 1.0);

    //Store world position for fragment shader
    output.wPos = mul(scene.world, pos);

    //Store screen space position for fragment shader
    output.pos = mul(scene.proj, mul(scene.view, output.wPos));

    //Store transformed normal for fragment shader
    output.fragNormal = normalize(mul(scene.world, float4(input.inNormal, 0.0)));

    //Store UV coordinates for fragment shader
    output.fragTexCoord = input.inTexCoord;

    return output;
}