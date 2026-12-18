/**
 * @file BufferTable.cpp
 * @brief Droplet::Graphics::Vulkan::BufferTable implementation
 */
#include "Graphics/Vulkan/Resources/StorageBufferTable.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <stdexcept>


#include "Graphics/Vulkan/Abstraction/Device.hpp"
#include "Graphics/Vulkan/Context/Context.hpp"
#include "Graphics/Vulkan/Resources/DeletionQueue.hpp"

namespace Droplet::Graphics::Vulkan
{
    namespace
    {
        constexpr std::uint32_t FIRST_CAPACITY = 64;
        constexpr std::uint32_t LIMIT_CAPACITY = 16384;

        /// every shader stage that can read from the table
        constexpr vk::ShaderStageFlags TABLE_STAGES = vk::ShaderStageFlagBits::eAllGraphics |
            vk::ShaderStageFlagBits::eCompute;
    }

    StorageBufferSlot::~StorageBufferSlot()
    {
        // tell the table to free index slot for this on destruction
        if (m_table)
        {
            m_table->Free(m_index);
        }
    }

    StorageBufferSlot& StorageBufferSlot::operator=(StorageBufferSlot&& other) noexcept
    {
        if (this != &other)
        {
            if (m_table)
            {
                m_table->Free(m_index);
            }
            m_table = std::exchange(other.m_table, nullptr);
            m_index = other.m_index;
        }
        return *this;
    }

    StorageBufferTable::StorageBufferTable(const Context& context, std::uint32_t framesInFlight)
        : m_context(context)
    {
        // update-after-bind storage sets have their own limits that are usually larger than normal storage buffers
        const auto properties = context.GetPhysicalDevice().getProperties2<
            vk::PhysicalDeviceProperties2,
            vk::PhysicalDeviceVulkan12Properties>();

        const vk::PhysicalDeviceLimits& limits = properties.get<vk::PhysicalDeviceProperties2>().properties.limits;
        const vk::PhysicalDeviceVulkan12Properties& vulkan12 = properties.get<vk::PhysicalDeviceVulkan12Properties>();

        m_maxCapacity = USE_BINDLESS
                            ? std::min({
                                LIMIT_CAPACITY, vulkan12.maxPerStageDescriptorUpdateAfterBindStorageBuffers,
                                vulkan12.maxDescriptorSetUpdateAfterBindStorageBuffers
                            })
                            : std::min({
                                LIMIT_CAPACITY, limits.maxPerStageDescriptorStorageBuffers,
                                limits.maxDescriptorSetStorageBuffers
                            });
        m_capacity = std::min(FIRST_CAPACITY, m_maxCapacity);
        m_offsetAlignment = limits.minStorageBufferOffsetAlignment;


        // --- Descriptor Set ------------------------------------------------------------------------------------------
        // one binding, an array of up to m_maxCapacity; sets are allocated with the current capacity
        constexpr vk::DescriptorBindingFlags bindingFlags = USE_BINDLESS
                                                                ? vk::DescriptorBindingFlagBits::ePartiallyBound |
                                                                vk::DescriptorBindingFlagBits::eVariableDescriptorCount
                                                                | vk::DescriptorBindingFlagBits::eUpdateAfterBind |
                                                                vk::DescriptorBindingFlagBits::eUpdateUnusedWhilePending
                                                                : vk::DescriptorBindingFlagBits::ePartiallyBound |
                                                                vk::DescriptorBindingFlagBits::eVariableDescriptorCount;

        const vk::DescriptorSetLayoutBindingFlagsCreateInfo flagsInfo{
            .bindingCount = 1, .pBindingFlags = &bindingFlags
        };
        const vk::DescriptorSetLayoutBinding binding{
            .binding = 0,
            .descriptorType = vk::DescriptorType::eStorageBuffer,
            .descriptorCount = m_maxCapacity,
            .stageFlags = TABLE_STAGES
        };
        m_layout = vk::raii::DescriptorSetLayout(context.GetDevice(), vk::DescriptorSetLayoutCreateInfo{
                                                     .pNext = &flagsInfo,
                                                     .flags = USE_BINDLESS
                                                                  ? vk::DescriptorSetLayoutCreateFlagBits::eUpdateAfterBindPool
                                                                  : vk::DescriptorSetLayoutCreateFlags{},
                                                     .bindingCount = 1,
                                                     .pBindings = &binding
                                                 });

        // create zero buffer for when no index is set
        m_zeroBuffer = Buffer::Create(context.GetAllocator(), BufferCreateOptions::Storage(ZERO_BUFFER_SIZE));
        constexpr std::array<std::byte, ZERO_BUFFER_SIZE> zeros{};
        m_zeroBuffer.Write(zeros.data(), zeros.size());
        m_entries.push_back(Entry{
            .buffer = m_zeroBuffer.Get(),
            .offset = 0,
            .range = vk::WholeSize,
            .version = m_nextVersion++
        });

        // when not using bindless there needs to be one descriptor set entry for every buffer up to capacity
        const std::uint32_t setCount = USE_BINDLESS ? 1 : framesInFlight;
        for (std::uint32_t setIndex = 0; setIndex < setCount; ++setIndex)
        {
            m_sets.push_back(AllocateSet(m_capacity));
            Write(m_sets.back());
        }
    }


    StorageBufferSlot StorageBufferTable::Add(vk::Buffer buffer, vk::DeviceSize offset, vk::DeviceSize range)
    {
        if (!buffer)
        {
            throw std::invalid_argument("Invalid/no buffer");
        }
        if (offset % m_offsetAlignment != 0)
        {
            throw std::invalid_argument(
                "Offset incorrectly aligned; must be a multiple of minStorageBufferOffsetAlignment");
        }

        std::uint32_t index = 0;
        if (!m_free.empty())
        {
            index = m_free.back();
            m_free.pop_back();
        }
        else
        {
            index = static_cast<std::uint32_t>(m_entries.size());
            if (index >= m_maxCapacity)
            {
                throw std::runtime_error("StorageBufferTable: more buffers than the device allows in one array");
            }
            m_entries.emplace_back();
            while (index >= m_capacity)
            {
                m_capacity = std::min(m_capacity * 2, m_maxCapacity); // the sets grow in BeginFrame
            }
        }
        m_entries[index] = Entry{
            .buffer = buffer,
            .offset = offset,
            .range = range,
            .version = m_nextVersion++
        };
        return StorageBufferSlot(*this, index);
    }


    void StorageBufferTable::Free(std::uint32_t index)
    {
        // gpu is done with the buffer, so the index can be reused for another
        m_entries[index] = Entry{};
        m_free.push_back(index);
    }

    void StorageBufferTable::BeginFrame(
        std::uint32_t frameSlot,
        DeletionQueue& deletionQueue,
        const QueueTimelineValues& retireValues)
    {
        uint32_t slot = frameSlot;
        if constexpr (USE_BINDLESS)
        {
            slot = 0;
        }
        FrameSet& frameSet = m_sets[slot];

        if (frameSet.capacity < m_capacity)
        {
            FrameSet larger = AllocateSet(m_capacity);
            if constexpr (USE_BINDLESS)
            {
                deletionQueue.Retire(std::move(frameSet), retireValues);
            }
            frameSet = std::move(larger);
        }
        Write(frameSet);
    }

    vk::DescriptorSet StorageBufferTable::Set(std::uint32_t frameSlot) const
    {
        return *m_sets[USE_BINDLESS ? 0 : frameSlot].set;
    }


    StorageBufferTable::FrameSet StorageBufferTable::AllocateSet(std::uint32_t capacity) const
    {
        FrameSet frameSet;
        const vk::DescriptorPoolSize poolSize{
            .type = vk::DescriptorType::eStorageBuffer, .descriptorCount = capacity
        };
        frameSet.pool = vk::raii::DescriptorPool(m_context.GetDevice(), vk::DescriptorPoolCreateInfo{
                                                     .flags = vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet
                                                     | (USE_BINDLESS
                                                            ? vk::DescriptorPoolCreateFlagBits::eUpdateAfterBind
                                                            : vk::DescriptorPoolCreateFlags{}),
                                                     .maxSets = 1,
                                                     .poolSizeCount = 1,
                                                     .pPoolSizes = &poolSize
                                                 });

        const vk::DescriptorSetVariableDescriptorCountAllocateInfo countInfo{
            .descriptorSetCount = 1, .pDescriptorCounts = &capacity
        };
        const vk::DescriptorSetLayout layout = *m_layout;
        vk::raii::DescriptorSets sets(m_context.GetDevice(), vk::DescriptorSetAllocateInfo{
                                          .pNext = &countInfo,
                                          .descriptorPool = *frameSet.pool,
                                          .descriptorSetCount = 1,
                                          .pSetLayouts = &layout
                                      });
        frameSet.set = std::move(sets.front());
        frameSet.capacity = capacity;
        frameSet.writtenVersions.assign(capacity, 0);
        return frameSet;
    }

    void StorageBufferTable::Write(FrameSet& frameSet)
    {
        std::vector<vk::DescriptorBufferInfo> infos;
        std::vector<std::uint32_t> indices;
        const auto count = std::min<std::size_t>(m_entries.size(), frameSet.capacity);

        for (std::uint32_t index = 0; index < count; ++index)
        {
            const Entry& entry = m_entries[index];
            if (!entry.buffer || frameSet.writtenVersions[index] == entry.version)
            {
                continue;
            }
            infos.push_back({.buffer = entry.buffer, .offset = entry.offset, .range = entry.range});
            indices.push_back(index);
            frameSet.writtenVersions[index] = entry.version;
        }

        std::vector<vk::WriteDescriptorSet> writes;
        writes.reserve(indices.size());

        for (std::size_t writeIndex = 0; writeIndex < indices.size(); ++writeIndex)
        {
            writes.push_back({
                .dstSet = *frameSet.set,
                .dstBinding = 0,
                .dstArrayElement = indices[writeIndex],
                .descriptorCount = 1,
                .descriptorType = vk::DescriptorType::eStorageBuffer,
                .pBufferInfo = &infos[writeIndex]
            });
        }
        if (!writes.empty())
        {
            m_context.GetDevice().updateDescriptorSets(writes, {});
        }
    }

    // =================================================================================================================
    // PerFrameBuffers
    // =================================================================================================================
    PerFrameBuffers::PerFrameBuffers(const Context& context, StorageBufferTable& table, DeletionQueue& deletionQueue,
                                     std::uint32_t framesInFlight)
        :
        m_context(context),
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

            copy.slot = StorageBufferSlot{};
            copy.buffer = Buffer::Create(m_context.GetAllocator(), BufferCreateOptions::Storage(capacity));
            copy.slot = m_table.Add(copy.buffer.Get());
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
