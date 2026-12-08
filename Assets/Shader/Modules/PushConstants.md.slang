/**
* @file PushConstants.md.slang
* @brief Defines a PushConstants to make sure they are the same everywhere
*/
#language slang 2026

module push_constants;

public struct PushConstants
{
    float4x4 world;
    float3 cameraDir;
    float effectStrength;
    float3 cameraPos;
    float32_t time;
    float4 color;
    uint32_t sampler;
    uint32_t lightCount;
    uint32_t lightBuffer; // table index of this frame's lights (set 1)
    uint32_t padding;
};

[[vk::push_constant]] public PushConstants pc;