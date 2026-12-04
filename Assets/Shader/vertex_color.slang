// The renderer's shader for P3C4 dynamic geometry (debug lines and shapes): vertex colour, unlit

import "Modules/SceneData.md.slang";

struct VertexInput
{
    float3 position : POSITION;
    float4 color    : COLOR;
};

struct VertexOutput
{
    float4 position : SV_Position;
    float4 color    : COLOR;
};

[shader("vertex")]
VertexOutput vMain(VertexInput input)
{
    VertexOutput output;
    output.position = mul(scene.proj, mul(scene.view, mul(scene.world, float4(input.position, 1.0))));
    output.color = input.color;
    return output;
}

[shader("fragment")]
float4 fMain(VertexOutput input) : SV_Target
{
    return input.color;
}
