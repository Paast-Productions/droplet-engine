/**
 * @brief Baseline helper module for storage buffers. The renderer binds all storage buffers to the same set at 1.
 * @file GpuBuffers.md.slang
 * @details see "Docs/Rendering/Storage Buffers" for more info.
 */
#language slang 2026

module gpu_buffers;

// important: this serves set 1 for storage buffers.
[[vk::binding(0, 1)]] 
public ByteAddressBuffer gpuBuffers[];

/// The element at index of a buffer holding an array of type T from its start
/// T must match the C++ equivalent     
public T LoadElement<T>(uint buffer, uint index)
{
    return gpuBuffers[buffer].Load<T>(index * sizeof(T));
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
