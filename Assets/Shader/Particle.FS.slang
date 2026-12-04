// Particle emitter fragment stage: the emitter's texture tinted by the particle colour
import "Modules/SceneData.md.slang";

struct MaterialPushConstants { uint texture_default; };
[[vk::push_constant]] MaterialPushConstants pc;

layout(set = 2, binding = 0) Sampler2D textureArr[];

struct FSInput
{
    [[vk::location(0)]] float2 uv : TEXCOORD0;
    [[vk::location(1)]] float4 color : COLOR;
};

[shader("fragment")]
float4 main(FSInput input) : SV_TARGET
{
    return textureArr[pc.texture_default].Sample(input.uv) * input.color;
}
