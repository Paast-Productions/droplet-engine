import "Modules/PushConstants.md.slang"; // Push Constants
import "Modules/View.md.slang"; // the view's camera, time and lights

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
    float4 color = textureArr[pc.sampler].Sample(uv);
    
    float3 camToFrag = normalize(camera.position.xyz - vertIn.wPos.xyz);

    float viewDotNormal = (dot(vertIn.fragNormal.xyz, camToFrag));
    const float viewLighting = saturate((viewDotNormal + 1.0) / 2.0);
    color.xyz *= lerp(float3(1.0), viewLighting.xxx, saturate(pc.effectStrength));
    return float4(color) * pc.color;
    //return float4(uv, 0.0, 1.0);
}
