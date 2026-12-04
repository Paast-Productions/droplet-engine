/**
 * @file SceneData.md.slang
 * @brief Per-draw scene uniforms; named material table indices remain in push constants.
 */
#language slang 2026

module scene_data;

public struct ShaderSceneData
{
    float4x4 world;
    float4x4 view;
    float4x4 proj;
    float4 cameraDir;
    float4 cameraPos;
    float4 clearColor;
    float time;
    uint lightCount;
    uint2 padding;
};

[[vk::binding(0, 0)]] public ConstantBuffer<ShaderSceneData> scene;
