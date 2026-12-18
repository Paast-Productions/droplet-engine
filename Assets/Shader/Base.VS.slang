import "Modules/PushConstants.md.slang"; // Push Constants
import "Modules/View.md.slang"; // the view's camera, time and lights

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
    output.wPos = mul(pc.world, pos);
    output.pos = mul(camera.proj, mul(camera.view, output.wPos));
    output.fragNormal = normalize(mul(pc.world, float4(input.inNormal, 0.0)));
    output.fragTexCoord = input.inTexCoord;
    return output;
}