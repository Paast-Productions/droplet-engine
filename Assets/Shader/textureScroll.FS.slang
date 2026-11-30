struct PushConstants
{
    float4x4 world;
    float4 cameraDir;
    float4 cameraPos;
    float4 clearColor;
    float32_t time;
    uint32_t sampler;
};

[[vk::push_constant]] PushConstants pc;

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
    float4 color = texture[pc.sampler].Sample(float2(vertIn.fragTexCoord.x + pc.time, 1.0 - vertIn.fragTexCoord.y + pc.time)).rgba;

    clip(color.w - 0.5);

    float3 camToFrag = normalize(pc.cameraPos.xyz - vertIn.wPos.xyz);

    float viewDotNormal = abs(dot(vertIn.fragNormal.xyz, camToFrag));
    color.xyz *= saturate((viewDotNormal + 1.0.rrr) / 2.0);
    return float4(color);
}