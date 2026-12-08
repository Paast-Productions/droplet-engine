// The renderer's shader for P3C4 dynamic geometry (debug lines and shapes): vertex colour, unlit

import "Modules/PushConstants.md.slang"; // the push constants every scene shader shares (Common::PushConstantData)
import "Modules/View.md.slang"; // the view's camera, time and lights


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
    output.position = mul(camera.proj, mul(camera.view, mul(pc.world, float4(input.position, 1.0))));
    output.color = input.color;
    return output;
}

[shader("fragment")]
float4 fMain(VertexOutput input) : SV_Target
{
    return input.color * pc.color;
}
