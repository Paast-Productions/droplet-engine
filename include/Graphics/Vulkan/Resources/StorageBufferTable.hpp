/**
 * @file BufferTable.hpp
 * @brief The storage buffer array that shaders index with named buffer_* push-constant fields (set 1)
 */

#pragma once

#include <cstdint>
#include <utility>
#include <vector>

#include <vulkan/vulkan_raii.hpp>

#include "Graphics/Render/Handles.hpp"
#include "Graphics/Vulkan/Abstraction/Buffer.hpp"
#include "Graphics/RenderGraph/QueueTimelineValues.hpp"

namespace Droplet::Graphics::Vulkan
{
    class Context;
    class DeletionQueue;
    class StorageBufferTable;

    /// @brief An index in the texture table, freed when the slot is destroyed (retire it with its image)
    class StorageBufferSlot
    {
    public:
        StorageBufferSlot() = default;

        StorageBufferSlot(StorageBufferTable& table, std::uint32_t index) : m_table(&table), m_index(index)
        {
        }

        ~StorageBufferSlot();

        // no copy
        StorageBufferSlot(const StorageBufferSlot&) = delete;
        StorageBufferSlot& operator=(const StorageBufferSlot&) = delete;

        StorageBufferSlot(StorageBufferSlot&& other) noexcept
            : m_table(std::exchange(other.m_table, nullptr)), m_index(other.m_index)
        {
        }

        StorageBufferSlot& operator=(StorageBufferSlot&& other) noexcept;

        /// @brief The index shaders read the buffer with; 0 for an empty slot
        [[nodiscard]] std::uint32_t Index() const noexcept { return m_index; }

    private:
        StorageBufferTable* m_table = nullptr;
        std::uint32_t m_index = 0;
    };

    /**
     * @brief One array of storage buffers read by shaders and indexed into. Lights, Glyphdata, etc.
    * @details The descriptors carry no element type; shaders read them through gpu_buffers.md.slang. Index 0 holds a
     *         small zeroed buffer, so an unset index reads zeros. The array grows when it is full up to a maximum
     *          
     *         With USE_BINDLESS
     *         one set is updated at any time; otherwise each frame slot has a set, brought up to date by BeginFrame.
     *         An index always names the same range: data rewritten every frame needs a buffer (and slot) per frame
     *         slot, since earlier frames may still be reading the previous one
     */
    class StorageBufferTable
    {
    public:
        /// Buffer count for zeroed buffer at index 0
        static constexpr vk::DeviceSize ZERO_BUFFER_SIZE = 256;

        /**
         * @brief Creates the layout, the first sets and the zero buffer
         * @param context The device; must outlive the table
         * @param framesInFlight The number of frame slots
         */
        StorageBufferTable(const Context& context, std::uint32_t framesInFlight);
        ~StorageBufferTable() = default;

        // no copy no move
        StorageBufferTable(const StorageBufferTable&) = delete;
        StorageBufferTable& operator=(const StorageBufferTable&) = delete;
        StorageBufferTable(StorageBufferTable&&) = delete;
        StorageBufferTable& operator=(StorageBufferTable&&) = delete;

        /**
         * @brief Gives a buffer an index in the array
         * @param buffer The vulkan handle to the buffer being inserted
         * @param offset start of the, defaults to 0. Must be aligned to minStorageBufferOffsetAlignment
         * @param range the range shaders can read, defaults to vk::WholeSize to use the entire buffer.
         * @returns The slot holding the index; the index is reused once the slot is destroyed
         */
        [[nodiscard]] StorageBufferSlot Add(vk::Buffer buffer,
                                            vk::DeviceSize offset = 0,
                                            vk::DeviceSize range = vk::WholeSize);

        /**
         * @brief Brings the set the frame binds up to date
         * @param frameSlot The frame slot about to be recorded, whose previous frame the GPU has finished
         * @param deletionQueue Takes a replaced bindless set until the GPU is done with it
         * @param retireValues When the GPU is done with the frames recorded so far
         */
        void BeginFrame(std::uint32_t frameSlot, DeletionQueue& deletionQueue, const QueueTimelineValues& retireValues);

        /// @brief The set to bind at set 1
        [[nodiscard]] vk::DescriptorSet Set(std::uint32_t frameSlot) const;
        /// @brief Get the layout for table
        [[nodiscard]] vk::DescriptorSetLayout Layout() const noexcept { return *m_layout; }

    private:
        friend class StorageBufferSlot;

        /// @brief What an index currently holds; `version` changes whenever it is (re)assigned
        struct Entry
        {
            vk::Buffer buffer{}; ///< vulkan handle to the buffer object
            vk::DeviceSize offset{0}; ///< start of the memory range
            vk::DeviceSize range{0}; ///< size of the memory range starting from offset
            std::uint64_t version{0}; ///< if the entry updates the old one gets deleted and its version increments 
        };

        /// @brief A set with its own pool, and what it holds
        struct FrameSet
        {
            vk::raii::DescriptorPool pool{nullptr};
            vk::raii::DescriptorSet set{nullptr};
            std::uint32_t capacity = 0;
            std::vector<std::uint64_t> writtenVersions; ///< per index: the entry version this set holds
        };

        /// Makes the slot free for allocation
        void Free(std::uint32_t index);
        [[nodiscard]] FrameSet AllocateSet(std::uint32_t capacity) const;
        /// @brief Writes every index `frameSet` holds an old version of
        void Write(FrameSet& frameSet);

        const Context& m_context;
        std::uint32_t m_maxCapacity = 0; ///< the layout's descriptor count: the device limit, at most 65536
        std::uint32_t m_capacity = 0; ///< the count the sets are allocated with; doubles when full
        vk::DeviceSize m_offsetAlignment{1};
        vk::raii::DescriptorSetLayout m_layout{nullptr}; ///< layout for how the table binds to the shader
        Buffer m_zeroBuffer; ///< index 0
        std::vector<Entry> m_entries; ///< index 0 is the zero buffer, never handed out
        std::vector<std::uint32_t> m_free; ///< freed indices, reused first
        std::uint64_t m_nextVersion = 1; ///< for version tracking
        std::vector<FrameSet> m_sets; ///< one with USE_BINDLESS, else one per frame slot
    };

    /**
     * Storage buffers that are rewritten every frame
     */
    class PerFrameBuffers
    {
    public:
        /// smallest buffer made for a frame slot, useful for small sizes. Size of one memory page
        static constexpr vk::DeviceSize MINIMUM_CAPACITY = 4 * 1024;

        /**
         * 
         * @param context Context with device; must outline this
         * @param table Table that buffers get added too; must outlive htis
         * @param deletionQueue Takes removed buffers until the GPU is done with them; must outline this
         * @param framesInFlight The number of frame slots
         */
        PerFrameBuffers(
            const Context& context, 
            StorageBufferTable& table, 
            DeletionQueue& deletionQueue,
            std::uint32_t framesInFlight);
        ~PerFrameBuffers() = default;
        
        // no copy no move
        PerFrameBuffers(const PerFrameBuffers&) = delete;
        PerFrameBuffers& operator=(const PerFrameBuffers&) = delete;
        PerFrameBuffers(PerFrameBuffers&&) = delete;
        PerFrameBuffers& operator=(PerFrameBuffers&&) = delete;

        /**
         * @brief Creates a new buffer in the table, kept as the zero buffer until written to
         * @return The handle to the buffer. 
         */
        [[nodiscard]] Render::StorageBufferHandle Create();

        /**
         * Removes the buffer, its frame slot buffers are destroyed once the GPU is finished with them
         * @param buffer Handle of the buffer being removed
         * @param retireValues When the GPU will be finished with the frames recorded so far in the timeline
         * @note Nothing happens if buffer is invalid
         */
        void Remove(Render::StorageBufferHandle buffer, const QueueTimelineValues& retireValues);
        
        /**
         * Replaces a frame slot's contents, growing its buffer if needed
         * @param buffer A buffer from Create
         * @param frameSlot The frame slot being prepared whose previous frame is finished
         * @param data The bytes, can be empty
         * @returns The table index that shaders read this frame's data with, defaults to 0 (zero buffer)
         * @throws std::invalid_argument if buffer has been removed/is invalid
         */
        std::uint32_t Write(Render::StorageBufferHandle buffer, std::uint32_t frameSlot, std::span<const std::byte> data);
        
        /// Write for an array of plain structs, lay them out as the shader reads them
        template<typename T>
        std::uint32_t Write(Render::StorageBufferHandle buffer, std::uint32_t frameSlot, std::span<const T> elements)
        {
            static_assert(std::is_trivially_copyable_v<T>, "PerFrameBuffer: elements are copied as bytes");
            return Write(buffer, frameSlot, std::as_bytes(elements));
        }
        
        /// The table index of the frame slot's data; 0 if buffer was removed or never existed in that framesSlot
        [[nodiscard]] std::uint32_t Index(Render::StorageBufferHandle buffer, std::uint32_t frameSlot);
        
    private:
        /// one frame's slot copy, the buffer and its index
        struct SlotCopy
        {
            StorageBufferSlot slot;
            Buffer buffer;
        };
        
        /// One buffer, a copy per frame slot
        struct Entry
        {
            std::vector<SlotCopy> copies;
        };
        
        const Context &m_context;
        StorageBufferTable &m_table;
        DeletionQueue &m_deletionQueue;
        std::uint32_t m_framesInFlight{0};
        HandlePool<Render::StorageBufferTag, Entry> m_entries;
    };
}
