#include "Graphics/Vulkan/Compute/GpuCompute.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <limits>
#include <print>
#include <stdexcept>
#include <vector>

#include "Graphics/Vulkan/Abstraction/Buffer.hpp"
#include "Graphics/Vulkan/Abstraction/Shader.hpp"
#include "Graphics/Vulkan/Context/Context.hpp"
#include "Graphics/Vulkan/Core/VulkanUtils.hpp"

namespace Droplet::Graphics::Vulkan
{
    namespace
    {
        constexpr std::uint32_t SPIRV_MAGIC = 0x07230203;
        constexpr std::uint32_t WORD_SIZE = sizeof(std::uint32_t);

        void ValidateDispatch(const Compute::DispatchDesc& p_desc)
        {
            if (!p_desc.shader)
            {
                throw std::invalid_argument("Compute dispatch has no shader");
            }
            for (const std::uint32_t count : p_desc.groupCount)
            {
                if (count == 0)
                {
                    throw std::invalid_argument("Compute dispatch needs at least one work group on each axis");
                }
            }
            if (p_desc.pushConstants.size() > Compute::MAX_PUSH_CONSTANT_BYTES ||
                p_desc.pushConstants.size() % WORD_SIZE != 0)
            {
                throw std::invalid_argument("Compute push constants must be whole words, at most MAX_PUSH_CONSTANT_BYTES");
            }

            std::array<bool, Compute::MAX_BINDINGS> bound{};
            for (const Compute::BufferBinding& buffer : p_desc.buffers)
            {
                if (buffer.binding >= Compute::MAX_BINDINGS)
                {
                    throw std::invalid_argument("Compute buffer binding is out of range");
                }
                if (bound[buffer.binding])
                {
                    throw std::invalid_argument("Compute buffer binding is used twice");
                }
                bound[buffer.binding] = true;

                if (buffer.size == 0 || buffer.size % WORD_SIZE != 0)
                {
                    throw std::invalid_argument("Compute buffer size must be a non-zero multiple of 4 bytes");
                }
                if (buffer.initialData.size() > buffer.size || buffer.initialData.size() % WORD_SIZE != 0)
                {
                    throw std::invalid_argument("Compute initial data must be whole words and fit the buffer");
                }
            }
        }
    }

    /// @brief One dispatch: its buffers, descriptor set and command buffer, recorded and submitted by the constructor.
    class GpuComputeJob final : public Compute::ComputeJob
    {
    public:
        /// What the jobs of one GpuCompute share: its layouts and the queue they are submitted to.
        struct Target
        {
            vk::PipelineLayout pipelineLayout{};
            vk::DescriptorSetLayout setLayout{};
            const vk::raii::Queue* queue{nullptr};
            std::uint32_t queueFamily{0};
            QueueKind queueKind{QueueKind::Graphics};
        };

        GpuComputeJob(
            const Context& p_context,
            const Target& p_target,
            std::shared_ptr<ComputePipeline> p_pipeline,
            const Compute::DispatchDesc& p_desc);

        /// @brief Waits for the GPU if the job is still running, so its buffers are not freed in use.
        ~GpuComputeJob() override;

        [[nodiscard]] bool IsComplete() override;
        void WaitUntilComplete() override;
        [[nodiscard]] std::span<const std::byte> GetResult(std::uint32_t p_binding) const override;

    private:
        struct Slot
        {
            std::uint32_t binding{0};
            vk::DeviceSize size{0};
            Buffer device;              ///< storage buffer the shader reads and writes
            Buffer staging;             ///< initial data, copied into device; empty without
            Buffer readback;            ///< host-visible copy of device; empty unless read back
            std::byte* mapped{nullptr}; ///< readback's memory, mapped until the job is destroyed
        };

        void CreateBuffers(const Compute::DispatchDesc& p_desc);
        void CreateCommands(const Target& p_target);
        void CreateDescriptorSet(const Target& p_target);
        void Record(const Target& p_target, const Compute::DispatchDesc& p_desc);
        void RecordWork(vk::CommandBuffer cmd, const Target& p_target, const Compute::DispatchDesc& p_desc);
        void Submit(const Target& p_target);
        void MarkComplete();

        [[nodiscard]] const vk::raii::Device& Device() const { return m_context->GetDevice(); }

        const Context* m_context; ///< Not owned; outlives the job.
        std::shared_ptr<ComputePipeline> m_pipeline; ///< the pipeline run; kept alive until the job is destroyed
        std::vector<Slot> m_slots;

        vk::raii::CommandPool m_commandPool{nullptr}; ///< transient; frees the command buffer with it
        vk::CommandBuffer m_commandBuffer{};
        vk::raii::Fence m_fence{nullptr};
        vk::raii::DescriptorPool m_descriptorPool{nullptr}; ///< one set; frees it with the pool
        vk::DescriptorSet m_descriptorSet{};

        bool m_complete{false};
    };

    GpuComputeJob::GpuComputeJob(
        const Context& p_context,
        const Target& p_target,
        std::shared_ptr<ComputePipeline> p_pipeline,
        const Compute::DispatchDesc& p_desc)
        : m_context(&p_context),
          m_pipeline(std::move(p_pipeline))
    {
        CreateBuffers(p_desc);
        CreateCommands(p_target);
        CreateDescriptorSet(p_target);
        Record(p_target, p_desc);
        Submit(p_target);
    }

    GpuComputeJob::~GpuComputeJob()
    {
        if (!m_complete)
        {
            try
            {
                WaitUntilComplete();
            }
            catch (const std::exception& exception)
            {
                std::println("Compute job: waiting for the GPU failed: {}", exception.what());
            }
        }
        for (Slot& slot : m_slots)
        {
            if (slot.mapped)
            {
                slot.readback.Unmap();
                slot.mapped = nullptr;
            }
        }
    }

    void GpuComputeJob::CreateBuffers(const Compute::DispatchDesc& p_desc)
    {
        const vma::raii::Allocator& allocator = m_context->GetAllocator();

        m_slots.resize(p_desc.buffers.size());
        for (std::size_t i = 0; i < p_desc.buffers.size(); ++i)
        {
            const Compute::BufferBinding& binding = p_desc.buffers[i];
            Slot& slot = m_slots[i];
            slot.binding = binding.binding;
            slot.size = binding.size;

            slot.device = Buffer::Create(
                allocator,
                BufferCreateOptions::Storage(binding.size, MemoryAccess::GpuOnly, vk::BufferUsageFlagBits::eTransferSrc));

            if (!binding.initialData.empty())
            {
                slot.staging = Buffer::Create(allocator, BufferCreateOptions::Staging(binding.initialData.size()));
                slot.staging.Write(binding.initialData.data(), binding.initialData.size());
            }

            if (binding.readback)
            {
                slot.readback = Buffer::Create(allocator, BufferCreateOptions::Readback(binding.size));
                slot.mapped = static_cast<std::byte*>(slot.readback.Map());
            }
        }
    }

    void GpuComputeJob::CreateCommands(const Target& p_target)
    {
        const vk::raii::Device& device = Device();

        m_commandPool = vk::raii::CommandPool(device, vk::CommandPoolCreateInfo{
            .flags = vk::CommandPoolCreateFlagBits::eTransient,
            .queueFamilyIndex = p_target.queueFamily
        });

        const vk::CommandBufferAllocateInfo allocateInfo{
            .commandPool = *m_commandPool,
            .level = vk::CommandBufferLevel::ePrimary,
            .commandBufferCount = 1
        };
        m_commandBuffer = (*device).allocateCommandBuffers(allocateInfo).front();

        m_fence = vk::raii::Fence(device, vk::FenceCreateInfo{});
    }

    void GpuComputeJob::CreateDescriptorSet(const Target& p_target)
    {
        const vk::raii::Device& device = Device();

        // a pool needs at least one descriptor, even for a job without buffers
        const std::uint32_t storageCount = std::max<std::uint32_t>(1, static_cast<std::uint32_t>(m_slots.size()));
        const vk::DescriptorPoolSize poolSize{
            .type = vk::DescriptorType::eStorageBuffer,
            .descriptorCount = storageCount
        };
        m_descriptorPool = vk::raii::DescriptorPool(device, vk::DescriptorPoolCreateInfo{
            .maxSets = 1,
            .poolSizeCount = 1,
            .pPoolSizes = &poolSize
        });

        // a plain handle, not vk::raii::DescriptorSet: the raii type frees the set when it dies, which needs a pool
        // created with eFreeDescriptorSet. The pool frees it instead.
        const vk::DescriptorSetLayout setLayout = p_target.setLayout;
        const vk::DescriptorSetAllocateInfo allocateInfo{
            .descriptorPool = *m_descriptorPool,
            .descriptorSetCount = 1,
            .pSetLayouts = &setLayout
        };
        m_descriptorSet = (*device).allocateDescriptorSets(allocateInfo).front();

        std::vector<vk::DescriptorBufferInfo> bufferInfos;
        bufferInfos.reserve(m_slots.size());
        for (const Slot& slot : m_slots)
        {
            bufferInfos.push_back(vk::DescriptorBufferInfo{
                .buffer = slot.device.Get(),
                .offset = 0,
                .range = vk::WholeSize
            });
        }

        std::vector<vk::WriteDescriptorSet> writes;
        writes.reserve(m_slots.size());
        for (std::size_t i = 0; i < m_slots.size(); ++i)
        {
            writes.push_back(vk::WriteDescriptorSet{
                .dstSet = m_descriptorSet,
                .dstBinding = m_slots[i].binding,
                .dstArrayElement = 0,
                .descriptorCount = 1,
                .descriptorType = vk::DescriptorType::eStorageBuffer,
                .pBufferInfo = &bufferInfos[i]
            });
        }
        if (!writes.empty())
        {
            (*device).updateDescriptorSets(writes, {});
        }
    }

    void GpuComputeJob::Record(const Target& p_target, const Compute::DispatchDesc& p_desc)
    {
        const vk::CommandBuffer cmd = m_commandBuffer;
        cmd.begin(vk::CommandBufferBeginInfo{.flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit});

        // the zone ends before the command buffer does: GpuZone writes its end timestamp into the buffer
        const GpuProfiler& profiler = m_context->GetGpuProfiler();
        profiler.Collect(p_target.queueKind, cmd);
        {
            const GpuZone zone{profiler, p_target.queueKind, cmd, p_desc.name.c_str()};
            RecordWork(cmd, p_target, p_desc);
        }

        cmd.end();
    }

    void GpuComputeJob::RecordWork(vk::CommandBuffer cmd, const Target& p_target, const Compute::DispatchDesc& p_desc)
    {

        // the initial contents: the data, then zeros for the rest of the buffer
        for (const Slot& slot : m_slots)
        {
            const vk::DeviceSize initialSize = slot.staging ? slot.staging.GetSize() : 0;
            if (slot.staging)
            {
                cmd.copyBuffer(slot.staging.Get(), slot.device.Get(), vk::BufferCopy{0, 0, initialSize});
            }
            if (initialSize < slot.size)
            {
                cmd.fillBuffer(slot.device.Get(), initialSize, slot.size - initialSize, 0);
            }
        }

        const auto barrier = [&cmd](
            vk::PipelineStageFlags2 p_srcStage,
            vk::AccessFlags2 p_srcAccess,
            vk::PipelineStageFlags2 p_dstStage,
            vk::AccessFlags2 p_dstAccess)
        {
            const vk::MemoryBarrier2 memoryBarrier{
                .srcStageMask = p_srcStage,
                .srcAccessMask = p_srcAccess,
                .dstStageMask = p_dstStage,
                .dstAccessMask = p_dstAccess
            };
            cmd.pipelineBarrier2(vk::DependencyInfo{
                .memoryBarrierCount = 1,
                .pMemoryBarriers = &memoryBarrier
            });
        };

        barrier(
            vk::PipelineStageFlagBits2::eAllTransfer,
            vk::AccessFlagBits2::eTransferWrite,
            vk::PipelineStageFlagBits2::eComputeShader,
            vk::AccessFlagBits2::eShaderStorageRead | vk::AccessFlagBits2::eShaderStorageWrite);

        cmd.bindPipeline(vk::PipelineBindPoint::eCompute, *m_pipeline->pipeline);
        cmd.bindDescriptorSets(vk::PipelineBindPoint::eCompute, p_target.pipelineLayout, 0, m_descriptorSet, {});
        if (!p_desc.pushConstants.empty())
        {
            cmd.pushConstants(
                p_target.pipelineLayout,
                vk::ShaderStageFlagBits::eCompute,
                0,
                static_cast<std::uint32_t>(p_desc.pushConstants.size()),
                p_desc.pushConstants.data());
        }
        cmd.dispatch(p_desc.groupCount[0], p_desc.groupCount[1], p_desc.groupCount[2]);

        const bool anyReadback = std::ranges::any_of(m_slots, [](const Slot& p_slot) { return static_cast<bool>(p_slot.readback); });
        if (anyReadback)
        {
            barrier(
                vk::PipelineStageFlagBits2::eComputeShader,
                vk::AccessFlagBits2::eShaderStorageWrite,
                vk::PipelineStageFlagBits2::eAllTransfer,
                vk::AccessFlagBits2::eTransferRead);

            for (const Slot& slot : m_slots)
            {
                if (slot.readback)
                {
                    cmd.copyBuffer(slot.device.Get(), slot.readback.Get(), vk::BufferCopy{0, 0, slot.size});
                }
            }

            barrier(
                vk::PipelineStageFlagBits2::eAllTransfer,
                vk::AccessFlagBits2::eTransferWrite,
                vk::PipelineStageFlagBits2::eHost,
                vk::AccessFlagBits2::eHostRead);
        }

    }

    void GpuComputeJob::Submit(const Target& p_target)
    {
        const vk::SubmitInfo submit{
            .commandBufferCount = 1,
            .pCommandBuffers = &m_commandBuffer
        };
        p_target.queue->submit(submit, *m_fence);
    }

    bool GpuComputeJob::IsComplete()
    {
        if (!m_complete && m_fence.getStatus() == vk::Result::eSuccess)
        {
            MarkComplete();
        }
        return m_complete;
    }

    void GpuComputeJob::WaitUntilComplete()
    {
        if (m_complete)
        {
            return;
        }
        Utils::CheckResult(
            Device().waitForFences(*m_fence, vk::True, std::numeric_limits<std::uint64_t>::max()),
            "Compute job: waiting for the fence failed");
        MarkComplete();
    }

    std::span<const std::byte> GpuComputeJob::GetResult(std::uint32_t p_binding) const
    {
        if (!m_complete)
        {
            throw std::logic_error("Compute job is not complete; check IsComplete or WaitUntilComplete first");
        }
        for (const Slot& slot : m_slots)
        {
            if (slot.binding != p_binding)
            {
                continue;
            }
            if (!slot.readback)
            {
                break;
            }
            return std::span<const std::byte>(slot.mapped, static_cast<std::size_t>(slot.size));
        }
        throw std::invalid_argument("Compute job has no readback buffer at that binding");
    }

    void GpuComputeJob::MarkComplete()
    {
        // the GPU wrote the readbacks; make them visible to the host if the memory is not coherent
        for (const Slot& slot : m_slots)
        {
            if (slot.readback)
            {
                slot.readback.Invalidate(0, slot.size);
            }
        }
        m_complete = true;
    }

    GpuCompute::GpuCompute(const Context& p_context)
        : m_context(&p_context)
    {
        const vk::raii::Device& device = m_context->GetDevice();

        std::array<vk::DescriptorSetLayoutBinding, Compute::MAX_BINDINGS> bindings{};
        for (std::uint32_t binding = 0; binding < Compute::MAX_BINDINGS; ++binding)
        {
            bindings[binding] = vk::DescriptorSetLayoutBinding{
                .binding = binding,
                .descriptorType = vk::DescriptorType::eStorageBuffer,
                .descriptorCount = 1,
                .stageFlags = vk::ShaderStageFlagBits::eCompute
            };
        }
        m_setLayout = vk::raii::DescriptorSetLayout(device, vk::DescriptorSetLayoutCreateInfo{
            .bindingCount = Compute::MAX_BINDINGS,
            .pBindings = bindings.data()
        });

        const vk::PushConstantRange pushConstantRange{
            .stageFlags = vk::ShaderStageFlagBits::eCompute,
            .offset = 0,
            .size = Compute::MAX_PUSH_CONSTANT_BYTES
        };
        const vk::DescriptorSetLayout setLayout = *m_setLayout;
        m_pipelineLayout = vk::raii::PipelineLayout(device, vk::PipelineLayoutCreateInfo{
            .setLayoutCount = 1,
            .pSetLayouts = &setLayout,
            .pushConstantRangeCount = 1,
            .pPushConstantRanges = &pushConstantRange
        });

        // a compute family that cannot draw keeps compute off the graphics queue; without one, graphics runs it
        m_queue = m_context->FindQueue(QueueKind::Compute);
        if (!m_queue)
        {
            m_queue = &m_context->GetGraphicsQueue();
        }
        m_queueFamily = m_context->GetQueueInfo().FamilyOrGraphics(QueueKind::Compute);
        m_queueKind = m_context->FindQueue(QueueKind::Compute) ? QueueKind::Compute : QueueKind::Graphics;
    }

    GpuCompute::~GpuCompute()
    {
        for (const std::shared_ptr<GpuComputeJob>& job : m_inFlight)
        {
            try
            {
                job->WaitUntilComplete();
            }
            catch (const std::exception& exception)
            {
                std::println("GpuCompute: waiting for a job at shutdown failed: {}", exception.what());
            }
        }
    }

    std::shared_ptr<Compute::ComputeJob> GpuCompute::Dispatch(const Compute::DispatchDesc& p_desc)
    {
        ValidateDispatch(p_desc);
        Update();

        const GpuComputeJob::Target target{
            .pipelineLayout = *m_pipelineLayout,
            .setLayout = *m_setLayout,
            .queue = m_queue,
            .queueFamily = m_queueFamily,
            .queueKind = m_queueKind
        };
        auto job = std::make_shared<GpuComputeJob>(*m_context, target, GetPipeline(*p_desc.shader), p_desc);
        m_inFlight.push_back(job);
        return job;
    }

    void GpuCompute::Update()
    {
        std::erase_if(m_inFlight, [](const std::shared_ptr<GpuComputeJob>& p_job) { return p_job->IsComplete(); });
    }

    std::shared_ptr<ComputePipeline> GpuCompute::GetPipeline(const ShaderResource& p_shader)
    {
        Slang::ComPtr<slang::IBlob> byteCode = p_shader.GetByteCode();
        if (!byteCode)
        {
            throw std::runtime_error("Compute shader has no byte code");
        }

        if (const auto found = m_pipelines.find(&p_shader);
            found != m_pipelines.end() && found->second->byteCode.get() == byteCode.get())
        {
            return found->second;
        }

        const std::size_t byteSize = byteCode->getBufferSize();
        if (byteSize == 0 || byteSize % WORD_SIZE != 0)
        {
            throw std::runtime_error("Compute shader byte code is not whole SPIR-V words");
        }
        std::vector<std::uint32_t> words(byteSize / WORD_SIZE);
        std::memcpy(words.data(), byteCode->getBufferPointer(), byteSize);
        if (words.front() != SPIRV_MAGIC)
        {
            throw std::runtime_error("Compute shader byte code is not SPIR-V");
        }

        const Shader shader(m_context->GetDevice(), ShaderCreateInfo{
            .spirv = std::move(words),
            .stage = vk::ShaderStageFlagBits::eCompute,
            .entrypoint = "main"
        });
        const vk::ComputePipelineCreateInfo createInfo{
            .stage = shader.StageInfo(),
            .layout = *m_pipelineLayout
        };

        auto pipeline = std::make_shared<ComputePipeline>(ComputePipeline{
            .byteCode = byteCode,
            .pipeline = vk::raii::Pipeline(m_context->GetDevice(), nullptr, createInfo)
        });
        m_pipelines[&p_shader] = pipeline;
        return pipeline;
    }
}
