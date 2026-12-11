/**
 * @file PerFrameBuffers.hpp
 * @brief Buffers that hold data that gets rewritten every frame
 * @date 2026-12-08
 */
#pragma once

#include "Graphics/Render/Handles.hpp"
#include "Graphics/Vulkan/Resources/StorageBufferTable.hpp"

#include <type_traits>
#include <ranges>
#include <utility>
#include <vector>
#include <cstdint>
#include <span>

namespace Droplet::Graphics::Vulkan
{
    class Context;
    class DeletionQueue;
    /**
     * Storage buffers that are rewritten every frame. One for the whole device, rewritten every frameslot.
     */
    class PerFrameBuffers
    {
    public:
        /// smallest buffer size made for a frame slot, size of one memory page
        static constexpr vk::DeviceSize MINIMUM_CAPACITY = 4ull * 1024ull;

        /**
         * 
         * @param context Context with device; must outline this
         * @param table Table that buffers get added too; must outlive this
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
        PerFrameBuffers(const PerFrameBuffers&)            = delete;
        PerFrameBuffers& operator=(const PerFrameBuffers&) = delete;
        PerFrameBuffers(PerFrameBuffers&&)                 = delete;
        PerFrameBuffers& operator=(PerFrameBuffers&&)      = delete;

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
        std::uint32_t Write(
            Render::StorageBufferHandle buffer,
            std::uint32_t frameSlot,
            std::span<const std::byte> data);

        /// Write for an array of plain structs, lay them out as the shader reads them
        template <typename T>
        std::uint32_t Write(Render::StorageBufferHandle buffer, std::uint32_t frameSlot, std::span<const T> elements)
        {
            static_assert(std::is_trivially_copyable_v<T>, "PerFrameBuffer: elements need to be copyable as bytes");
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

        const Context& m_context;
        StorageBufferTable& m_table;
        DeletionQueue& m_deletionQueue;
        std::uint32_t m_framesInFlight{ 0 };
        HandlePool<Render::StorageBufferTag, Entry> m_entries;
    };

    /**
     * @brief An array of T that shaders read from a storage buffer, rewritten every frame.
     * @details Shaders read element i with LoadElement<T>(index, i), where index is what Write returned this frame
     *          and what gets put in the push constants or uniform buffer. T must match the shaders' struct. T much also
     *          be copyable as bytes.
     * @note The buffer is not removed on destruction: it lives as long as the device's PerFrameBuffers
     */
    template <typename T>
    class PerFrameArray
    {
        static_assert(std::is_trivially_copyable_v<T>, "PerFrameArray: elements need to be copyable as bytes");

    public:
        /// @param buffers the device's. Must outlive this
        explicit PerFrameArray(PerFrameBuffers& buffers)
        : m_buffers(&buffers),
          m_handle(buffers.Create())
        {
        }

        ~PerFrameArray() = default;

        // move only
        PerFrameArray(const PerFrameArray&)                = delete;
        PerFrameArray& operator=(const PerFrameArray&)     = delete;
        PerFrameArray(PerFrameArray&&) noexcept            = default;
        PerFrameArray& operator=(PerFrameArray&&) noexcept = default;

        /**
         * @brief Replaces the frame slot's elements
         * @returns The table index shaders read them with this frame; 0 (zero buffer) when there are none
         */
        std::uint32_t Write(std::uint32_t frameSlot, std::span<const T> elements)
        {
            return m_buffers->Write(m_handle, frameSlot, elements);
        }

        /**
         * @brief Replaces the frame slot's elements with `convert(source)` for every source
         * @tparam Sources range of input elements
         * @tparam Convert the convert function
         * @param frameSlot which frame this belongs to
         * @param sources data source
         * @param convert the function used to convert the source data to T elements 
         * @returns The table index shaders read them with this frame; 0 (the zero buffer) when there are none
         */
        template <std::ranges::input_range Sources, typename Convert>
        std::uint32_t Write(std::uint32_t frameSlot, const Sources& sources, Convert convert)
        {
            m_converted.clear();
            for (const auto& source : sources)
            {
                m_converted.push_back(convert(source));
            }

            return Write(frameSlot, std::span<const T>(m_converted));
        }

    private:
        PerFrameBuffers* m_buffers;           ///< pointer to buffers held elsewhere
        Render::StorageBufferHandle m_handle; ///< unique handle
        std::vector<T> m_converted;           ///< the last frame's elements, kept to reuse its capacity
    };
}
