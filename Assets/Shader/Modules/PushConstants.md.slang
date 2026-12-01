struct PushConstants
{
    float4x4 world;
    float4 cameraDir;
    float4 cameraPos;
    float4 clearColor;
    float32_t time;
    uint32_t sampler;
    uint32_t lightCount;
};

[[vk::push_constant]] PushConstants pc;