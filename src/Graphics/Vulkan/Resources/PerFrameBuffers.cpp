/**
 * @file PerFrameBuffers.cpp
 * @brief PerFrameBuffers implementation
 */
#include "Graphics/Vulkan/Resources/PerFrameBuffers.hpp"


#include <algorithm>
#include <optional>
#include <stdexcept>
#include <utility>

#include "Graphics/Vulkan/Context/Context.hpp"
#include "Graphics/Vulkan/Resources/DeletionQueue.hpp"


namespace Droplet::Graphics::Vulkan
{
    PerFrameBuffers::PerFrameBuffers(
        const Context& context,
        StorageBufferTable& table,
        DeletionQueue& deletionQueue,
        std::uint32_t framesInFlight)
    : m_context(context),
      m_table(table),
      m_deletionQueue(deletionQueue),
      m_framesInFlight(framesInFlight)
    {
    }

    Render::StorageBufferHandle PerFrameBuffers::Create()
    {
        Entry entry;
        entry.copies.resize(m_framesInFlight);
        return m_entries.Add(std::move(entry));
    }

    void PerFrameBuffers::Remove(Render::StorageBufferHandle buffer, const QueueTimelineValues& retireValues)
    {
        if (std::optional<Entry> entry = m_entries.Remove(buffer))
        {
            // frames in flight may still read any of its copies
            m_deletionQueue.Retire(std::move(*entry), retireValues);
        }
    }

    std::uint32_t PerFrameBuffers::Write(
        Render::StorageBufferHandle buffer,
        std::uint32_t frameSlot,
        std::span<const std::byte> data)
    {
        Entry* entry = m_entries.Get(buffer);
        if (!entry)
        {
            throw std::invalid_argument("Buffer was removed or never existed");
        }

        SlotCopy& copy = entry->copies.at(frameSlot);
        if (data.empty())
        {
            return copy.slot.Index();
        }

        // the slot's previous frame is finished. Its buffer and index can be replaced
        if (!copy.buffer || copy.buffer.GetSize() < data.size())
        {
            const vk::DeviceSize capacity = std::max<vk::DeviceSize>(data.size() * 2, MINIMUM_CAPACITY);

            copy.slot   = StorageBufferSlot{};
            copy.buffer = Buffer::Create(m_context.GetAllocator(), BufferCreateOptions::Storage(capacity));
            copy.slot   = m_table.Add(copy.buffer.Get());
        }

        copy.buffer.Write(data.data(), data.size());
        return copy.slot.Index();
    }

    std::uint32_t PerFrameBuffers::Index(Render::StorageBufferHandle buffer, std::uint32_t frameSlot)
    {
        const Entry* entry = m_entries.Get(buffer);
        return entry && frameSlot < entry->copies.size()
                   ? entry->copies[frameSlot].slot.Index()
                   : 0;
    }
}
