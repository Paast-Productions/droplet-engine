import "Modules/PushConstants.md.slang"; // Push Constants
import "Modules/View.md.slang"; // the view's camera, time and lights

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
    float3 color = texture[pc.sampler].Sample(float2(vertIn.fragTexCoord.x, 1.0 - vertIn.fragTexCoord.y)).rgb;

    float3 greyscale = dot(color, float3(0.299, 0.587, 0.114)).xxx;

    float3 camToFrag = normalize(camera.position.xyz - vertIn.wPos.xyz);

    float viewDotNormal = abs(dot(vertIn.fragNormal.xyz, camToFrag));
    const float viewLighting = saturate((viewDotNormal + 1.0) / 2.0);
    const float3 litColor = color * viewLighting;
    greyscale *= viewLighting;
    const float3 result = lerp(litColor, greyscale, saturate(pc.effectStrength));

    return float4(result, 1.0) * pc.color;
}
