/**
* @file PushConstants.md.slang
* @brief Defines a PushConstants to make sure they are the same everywhere
*/
#language slang 2026

module push_constants;

public struct PushConstants
{
    float4x4 world;
    uint32_t sampler;     // texture table index at set 2
    uint32_t reserved0;   // free: a material index, a light list
    uint32_t reserved1;
    uint32_t reserved2;
};

[[vk::push_constant]] public PushConstants pc;