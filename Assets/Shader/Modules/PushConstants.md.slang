/**
* @file PushConstants.md.slang
* @brief Defines a PushConstants to make sure they are the same everywhere
*/
#language slang 2026

module push_constants;

public struct PushConstants
{
    float4x4 world;
    float4 color;           // per-draw tint
    float effectStrength;   // per draw, what it does is up to the shader
    uint32_t sampler;       // texture table index at set 2
    uint32_t materialIndex; // draw's entry into material for this frame
    uint32_t reserved; // Free
};
[[vk::push_constant]] public PushConstants pc;