// Declare up to 16 `uint texture_<slotName>` and 16 `uint buffer_<slotName>` fields per shader stage.
// The material inspector reflects texture names; buffer indices can be provided by the component.
import "Modules/SceneData.md.slang";

struct MaterialPushConstants
{
    uint texture_default;
    // uint texture_normal;
    // uint texture_roughness;
    // uint buffer_lights;
};
[[vk::push_constant]] MaterialPushConstants pc;

//Definition of shader input values, must match vertex shader otherwise incorrect data will be read
struct FSInput 
{
    float4 pos : SV_Position;
    float4 wPos;
    float4 fragNormal;
    float2 fragTexCoord;
};

//Normally you would add a sampler without the "[]" but in bindless all used textures are bound to the same descriptor
// Each named texture_* push-constant field receives that material slot's bindless table index.
layout(set = 2, binding = 0) Sampler2D texture[];

[shader("fragment")]
float4 main(FSInput vertIn) : SV_TARGET 
{
    // Basic shading calculations
    float3 color = texture[pc.texture_default].Sample(float2(vertIn.fragTexCoord.x, 1.0 - vertIn.fragTexCoord.y)).rgb;

    float3 camToFrag = normalize(scene.cameraPos.xyz - vertIn.wPos.xyz);

    float viewDotNormal = abs(dot(vertIn.fragNormal.xyz, camToFrag));
    color *= saturate((viewDotNormal + 1.0.rrr) / 2.0);

    return float4(color, 1.0);
}
