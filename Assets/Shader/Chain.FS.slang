import "Modules/PushConstants.md.slang"; // Push Constants'
import "Modules/View.md.slang";          // the view's camera, time and lights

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
    float2 uv = float2(vertIn.fragTexCoord.x, vertIn.wPos.y);
    
    float4 color = textureArr[pc.sampler].Sample(uv);

    clip(color.w - 0.5);
    color.w = 1.0;

    float3 camToFrag = normalize(camera.position.xyz - vertIn.wPos.xyz);

    float viewDotNormal = (dot(vertIn.fragNormal.xyz, camToFrag));
    color.xyz *= saturate((viewDotNormal + 1.0.rrr) / 2.0);
    return float4(color);
}