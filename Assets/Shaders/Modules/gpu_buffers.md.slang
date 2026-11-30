/**
 * @brief Baseline helper module for storage buffers.
 * @file gpu_buffers.md.slang
 * @details  The renderer binds the storage buffer table to the same set every frame (1).
 * Unlike textures, storage buffers can contain any arbitrary data and carry no element type.
 * The type of data must be defined for the module, either in here, in the shader
 * or in some shared data types module.
 *
 * Example for text rendering glyps:
 *
 *     // textrendering.md.slang
 *     module testrendering;
 *     import "Modules/gpu_buffers.md.slang";
 *
 *     public struct Glyph {
 *          float4 scaleBias;
 *          float4 glyphBandScale;
 *          uint4 bandMaxTexCoords;
 *     };
 *     // this resolves to buffer is a storage buffer of Glyph, index is where in the buffer
 *     public Glyph LoadGlyph(uint buffer, uint index)
 *     {
 *          return LoadElement<Glyph>(buffer, index);
 *     }
 *
 *     public struct TextPushConstants
 *     {
 *         float4x4 model;
 *         float4 color;
 *
 *         uint textureID;      // the font (set 2) until step 2
 *         uint firstInstance;
 *         uint glyphBuffer;    // NEW: table index of this frame's glyph instances (set 1)
 *         uint padding;
 *     };
 *
 *     // text.slang
 *     import "Modules/textrendering.md.slang";
 *
 *     [[vk::push_constant]]
 *     ConstantBuffer<TextPushConstants> textPushConstants;
 *     // ... 
 *     
 *    [shader("fragment")]
 *    float4 fMain(VertexOutput input) : SV_TARGET
 *    {
 *        Glyph glyph = LoadGlyph(textPushConstants.glyphBuffer, input.glyphIndex);
 * 
 * Structs read through the table: only 4-byte scalars and float4/uint4-sized groups, and a total size that is a
 * multiple of 16 bytes (pad explicitly, on both sides). LoadElement steps by sizeof(T), which has no trailing
 * padding; StructuredBuffer and the C++ side round to 16. Guard the C++ struct with static_assert(sizeof % 16 == 0)
 * 
 * Index 0 is a zeroed buffer. If the buffer index is never set, it reads zeros. If an
 * index differs between invocations of one draw (per instance or per pixel) the index must be
 * wrapped in NonUniformResourceIndex.
 * https://docs.vulkan.org/guide/latest/extensions/VK_EXT_descriptor_indexing.html#_dynamic_non_uniform_indexing
 * https://docs.vulkan.org/tutorial/latest/Advanced_Vulkan_Compute/04_Subgroup_Operations/04_non_uniform_indexing.html
 *
 *
 */
 
module gpu_buffers;

// important: this serves set 1 for storage buffers.
[[vk::binding(0, 1)]] public ByteAddressBuffer gpuBuffers[];

/// The element at index of a buffer holding an array of type T from its start
/// T must match the C++ equivalent 
public T LoadElement<T>(uint buffer, uint index)
{
    return gpuBuffers[buffer].Load<T>(index * sizeof(T));
}

/// The value at a byte offset of a buffer; the offset must be a multiple of T's largest scalar (4 bytes)
/// T must match the C++ equivalent
public T LoadAt<T>(uint buffer, uint byteOffset)
{
    return gpuBuffers[buffer].Load<T>(byteOffset);
}

/// A run/slice of T in a buffer: which buffer, the first element, how many
/// T must match the C++ equivalent
/// @note similar to std::span

public struct BufferView<T>
{
    public uint buffer;
    public uint first;
    public uint count;

    /// The i-th element of the run
    public T Get(uint i)
    {
        return gpuBuffers[buffer].Load<T>((first + i) * sizeof(T));
    }
}
