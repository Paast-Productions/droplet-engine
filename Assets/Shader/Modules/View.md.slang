/**
* @file View.md.slang
* @brief The view's data at set 0, binding 0 of every scene shader, one per camera per frame
*/
#language slang 2026

module view;


public struct ViewBuffer
{
    float4x4 view;
    float4x4 proj;
    float4 position;   // the camera's position, world space
    float4 forward;    // the camera's forward direction, world space
    float4 clearColor; // the colour the view's image is cleared to
    float time;        // seconds since start
    uint lightCount;
    uint lightBuffer;  // storage buffer table index of this frame's lights (set 1)
    uint materialBuffer; // storage buffer table index for materials this frame
};

// ConstantBuffer compiles to uniform buffer in vulkan
[[vk::binding(0, 0)]] public ConstantBuffer<ViewBuffer> cameras[];

// bit of a hack  solution to not lose the uniform buffers as arrays behaviour
public property ViewBuffer camera
{
    get { return cameras[0]; }
}
