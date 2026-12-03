import "Modules/PushConstants.md.slang"; // Push Constants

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

    // clip(color.w - 0.5);
    color.a *= color.a;
    color.a *= 0.25;

    return float4(color);
}
