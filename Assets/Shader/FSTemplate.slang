// Values that are quick to receive in the shader but have limited space, 128-256 bytes
// pc.sampler is used for finding the texture in the Sampler2D array
import "Modules/PushConstants.md.slang"; // Push Constants
import "Modules/View.md.slang"; // the view's camera, time and lights

//Definition of shader input values, must match vertex shader otherwise incorrect data will be read
struct FSInput 
{
    float4 pos : SV_Position;
    float4 wPos;
    float4 fragNormal;
    float2 fragTexCoord;
};

//Normally you would add a sampler without the "[]" but in bindless all used textures are bound to the same descriptor
//To access a specific texture, the CPU sends the index through the PushConstants sampler.
layout(set = 2, binding = 0) Sampler2D texture[];

[shader("fragment")]
float4 main(FSInput vertIn) : SV_TARGET 
{
    // Basic shading calculations
    float3 color = texture[pc.sampler].Sample(float2(vertIn.fragTexCoord.x, 1.0 - vertIn.fragTexCoord.y)).rgb;

    float3 camToFrag = normalize(camera.position.xyz - vertIn.wPos.xyz);

    float viewDotNormal = abs(dot(vertIn.fragNormal.xyz, camToFrag));
    const float viewLighting = saturate((viewDotNormal + 1.0) / 2.0);
    color *= lerp(float3(1.0), viewLighting.xxx, saturate(pc.effectStrength));

    return float4(color, 1.0) * pc.color;
}
