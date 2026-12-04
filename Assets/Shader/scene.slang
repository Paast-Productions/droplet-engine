// The renderer's built-in scene shader, used when the default shaders are missing. Vertex layout P3N3UV2.

import "Modules/SceneData.md.slang";

struct MaterialPushConstants { uint texture_default; };
[[vk::push_constant]] MaterialPushConstants pc;

// set 1 is reserved for storage buffers (lights)
[[vk::binding(0, 2)]] Sampler2D textureArr[];

struct VertexInput
{
    float3 position : POSITION;
    float3 normal   : NORMAL;
    float2 uv       : TEXCOORD0;
};

struct VertexOutput
{
    float4 position    : SV_Position;
    float3 worldNormal : NORMAL;
    float2 uv          : TEXCOORD0;
};

[shader("vertex")]
VertexOutput vMain(VertexInput input)
{
    VertexOutput output;
    float4 world = mul(scene.world, float4(input.position, 1.0));
    output.position = mul(scene.proj, mul(scene.view, world));
    output.worldNormal = mul((float3x3)scene.world, input.normal); // fine for uniform scale
    output.uv = input.uv;
    return output;
}

[shader("fragment")]
float4 fMain(VertexOutput input) : SV_Target
{
    // one fixed directional light plus ambient, so the shape reads even with a flat texture
    float3 normal = normalize(input.worldNormal);
    float3 toLight = normalize(float3(0.4, 0.8, 0.6));
    float diffuse = max(dot(normal, toLight), 0.0);

    float3 albedo = textureArr[pc.texture_default].Sample(input.uv).rgb;
    return float4(albedo * (0.25 + 0.75 * diffuse), 1.0);
}
