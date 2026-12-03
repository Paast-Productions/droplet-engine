/**
* @file PushConstants.md.slang
* @brief Defines a PushConstants to make sure they are the same everywhere
*/
#language slang 2026

module push_constants;

public struct PushConstants
{
    float4x4 world;
    float4 cameraDir;
    float4 cameraPos;
    float4 clearColor;
    float32_t time;
    uint32_t sampler;
    uint32_t lightCount;
    uint32_t lightBuffer; // table index of this frame's lights (set 1)
};

[[vk::push_constant]] public PushConstants pc;