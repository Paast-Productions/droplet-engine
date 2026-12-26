import "Modules/PushConstants.md.slang"; // Push Constants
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
    float4 color = textureArr[pc.sampler].Sample(float2(vertIn.fragTexCoord.x, 1.0 - vertIn.fragTexCoord.y));

    clip(color.w - 0.5);
    color.w = 1.0;

    float3 camDist = camera.position.xyz - vertIn.wPos.xyz;
    float3 camToFrag = normalize(camDist);

//glint effect
    float f = fract(camera.time / 3.0) * 3.0;

    if (f < 2.1 && length(camDist) > 1.0)
    {
        if ((vertIn.pos.x / 1920.0 + vertIn.pos.y / 1080.0) + 0.01 > f && (vertIn.pos.x / 1920.0 + vertIn.pos.y / 1080.0) - 0.01 < f)
            return float4(1.0, 1.0, 1.0, 1.0);
        if ((vertIn.pos.x / 1920.0 + vertIn.pos.y / 1080.0) + 0.02 > f && (vertIn.pos.x / 1920.0 + vertIn.pos.y / 1080.0) - 0.02 < f)
            return float4(0.8, 0.8, 0.8, 1.0);
        if ((vertIn.pos.x / 1920.0 + vertIn.pos.y / 1080.0) + 0.03 > f && (vertIn.pos.x / 1920.0 + vertIn.pos.y / 1080.0) - 0.03 < f)
            return float4(0.5, 0.5, 0.5, 1.0);
    }

    float viewDotNormal = (dot(vertIn.fragNormal.xyz, camToFrag));
    color.xyz *= saturate((viewDotNormal + 1.0.rrr) / 2.0);
    return float4(color);
}