# Storage Buffers

## Bindless Storage Buffers

The advantage of bindless storage buffers are that we don't need binding, layout or descriptor sets per kind of data. All storage buffers get bound to set 1 once (per view/camera) as a big array. We can then access a specific buffer with an index, and then a section if its data with another index. This means that we are able to access the data in any of our storage buffers (glyphs, lights) from any shaders, provided we pass the index.

Because the data needs to take any shape, we refer to the storage buffers as an array of `ByteAddressBuffer`. The advantage of this is that we don't need to define a single shape of the data; a `StructuredBuffer<Light>` would tread everything as lights, for example. The tradeoff is that we still need to define what data we are accessing when we read from it, but `ByteAddressBuffer` has a templated function for this: `Load<T>`.

## Layout Rules



### Helper functions

Loading data at an offset is slightly messier than using a structured buffer. What was done before in `text.slang`:

```slang
struct GlyphInstance
{
    float4 scaleBias;
    float4 glyphBandScale;
    uint4 bandMaxTexCoords;
}; // define the data

[[vk::binding(0, 1)]]
StructuredBuffer<GlyphInstance> glyphInstances; // define structured buffer of GlyphInstance
// ...

struct TextPushConstants
{
// ...
    uint firstInstance;
// ...
};
[[vk::push_constant]]
ConstantBuffer<TextPushConstants> textPushConstants;

// ...

[shader("vertex")]
VertexOutput vMain(uint vertexID : SV_VertexID, uint instanceID : SV_InstanceID)
{
// ... 
uint glyphIndex = textPushConstants.firstInstance + instanceID;
GlyphInstance glyph = glyphInstances[glyphIndex];
// ...
}
```

Becomes a little bit more archaic if done with the raw ByteAddressBuffer. The array needs to know what index of its buffers its accessing and then where in that buffer it needs to access.

```slang
// GpuBuffers.md.slang
// gpuBuffers is defined GpuBuffer.md.slang
#language slang 2026

module GpuBuffers;

[[vk::binding(0, 1)]]
public ByteAddressBuffer gpuBuffers[]; // Every storage buffer, untyped. 
                                       // Must be public to be visible outside the module

// text.slang
import "Modules/GpuBuffers.md.slang";

// GlyphInstance has the same definition

struct TextPushConstants
{
// ...
    uint firstInstance;
    uint glyphBuffer; // NEW which buffer in the storage buffer table holds this frame's glyphs.
// ...
};

// ...

[shader("vertex")]
VertexOutput vMain(uint vertexID : SV_VertexID, uint instanceID : SV_InstanceID)
{
// ... 
uint glyphIndex = textPushConstants.firstInstance + instanceID;
GlyphInstance glyph = gpuBuffers[textPushConstants.glyphBuffer].Load<GlyphInstance>(glyphIndex * sizeof(GlyphInstance));
// ...
}
```

The untyped buffer array needs both the index for the glyphBuffer (which can change -- if we're not drawing text then there's no storage buffer for text!) and then the index into the array.

For general use there are two functions to make this process easier.

* `T LoadElement<T>(uint buffer, uint index)`: Gets the element in buffer (index) at index (index 0 in lights = first light from the vector/array). It does this by taking `sizeof(T) * index` to find the element.
* `struct BufferView<T>` A helper struct for when we want to access a storage buffer as a range, e.g. we want only the first five elements in Lights, or we want the middle three, or we want the first two and last two (would need two views). This is good for when we want one buffer that has several users, for example when cameras want to use lights at different indices.


So instead of `gpuBuffers[textPushConstants.glyphBuffer].Load<GlyphInstance>(glyphIndex * sizeof(GlyphInstance))` you'd write `LoadElement<GlyphInstance>(buffer, index)`, which is more workable and less error prone.

To make it even easier to work with (optional), you can also make a helper function.

#### In the shader

If it's put in the shader the function can access the push constants directly, but you'd need to redefine it for every shader.

```slang
// text.slang
import GpuModules.md.slang

// GlyphInstance at index of this frame's glyph buffer
GlyphInstance GetGlyph(uint index)
{
    return LoadElement<GlyphInstance>(textPushConstants.glyphBuffer, index);
}

[shader("vertex")]
VertexOutput vMain(uint vertexID : SV_VertexID, uint instanceID : SV_InstanceID)
{
// ... 
uint glyphIndex = textPushConstants.firstInstance + instanceID;
GlyphInstance glyph = GetGlyph(glyphIndex);
// ...
}
```

#### In a module

If the helpers are defined in a module, any shader that wants to access glyphs can do so, but it's a little more work.

```slang
// Modules/text.md.slang
#language slang 2026

module text;
import "GpuBuffers.md.slang"; // gpuBuffers

public struct GlyphInstance
{
    public float4 scaleBias;
    public float4 glyphBandScale;
    public uint4 bandMaxTexCoords;
};

/// GlyphInstance in buffer at bufferIndex at index 
public GlyphInstance GetGlyph(uint bufferIndex, uint index)
{
    return LoadElement<GlyphInstance>(bufferIndex, index);
}

// text.slang
// ...
GlyphInstance glyph = GetGlyph(textPushConstants.glyphBuffer, glyphIndex);
// ...
```