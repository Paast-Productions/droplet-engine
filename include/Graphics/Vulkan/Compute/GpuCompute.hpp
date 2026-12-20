/**
 * @file GpuCompute.hpp
 * @brief Vulkan::GpuCompute: runs Compute::ComputeSystem jobs on the compute queue, or the graphics queue without one.
 */
#pragma once

#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

#include <vulkan/vulkan_raii.hpp>

#include "Compute/ComputeSystem.hpp"
#include "Graphics/Vulkan/Abstraction/Device.hpp"
#include "Resource/Types/ShaderResource.hpp"

namespace Droplet::Graphics::Vulkan
{
    class Context;
    class GpuComputeJob;

    /// @brief A compute pipeline built from a shader asset. Jobs in flight keep theirs alive.
    struct ComputePipeline
    {
        Slang::ComPtr<slang::IBlob> byteCode; ///< SPIR-V the pipeline was built from; compared to detect a changed shader
        vk::raii::Pipeline pipeline{nullptr};
    };

    /// @brief Compute jobs with their own command buffer, descriptor set and fence. Each job is submitted on its own
    ///        and synchronised only with its fence, so it never waits on the render graph.
    /// @details One pipeline per shader asset, built on the first dispatch and rebuilt when the asset's byte code changes.
    ///          Not thread-safe: Dispatch, Update and the jobs' calls run on the main thread.
    class GpuCompute final : public Compute::ComputeSystem
    {
    public:
        /// @param p_context must outlive the system
        explicit GpuCompute(const Context& p_context);

        /// @brief Waits for the jobs still in flight.
        ~GpuCompute() override;

        GpuCompute(const GpuCompute&) = delete;
        GpuCompute& operator=(const GpuCompute&) = delete;
        GpuCompute(GpuCompute&&) = delete;
        GpuCompute& operator=(GpuCompute&&) = delete;

        [[nodiscard]] std::shared_ptr<Compute::ComputeJob> Dispatch(const Compute::DispatchDesc& p_desc) override;

        void Update() override;

    private:
        /// @brief The pipeline for `p_shader`, built if it is new or its byte code changed.
        [[nodiscard]] std::shared_ptr<ComputePipeline> GetPipeline(const ShaderResource& p_shader);

        const Context* m_context; ///< Not owned; outlives this.
        const vk::raii::Queue* m_queue{nullptr}; ///< the compute queue, or the graphics queue without one
        std::uint32_t m_queueFamily{0};          ///< family of m_queue
        QueueKind m_queueKind{QueueKind::Graphics}; ///< kind of m_queue, for profiling

        vk::raii::DescriptorSetLayout m_setLayout{nullptr}; ///< MAX_BINDINGS storage buffers, compute stage
        vk::raii::PipelineLayout m_pipelineLayout{nullptr}; ///< m_setLayout and MAX_PUSH_CONSTANT_BYTES push constants

        /// Keyed by shader asset. The entry keeps its byte code alive, so an equal key with another byte code is a reload.
        std::unordered_map<const ShaderResource*, std::shared_ptr<ComputePipeline>> m_pipelines;

        /// Jobs the GPU may still be using. Their buffers must outlive the GPU work, so they are held here.
        std::vector<std::shared_ptr<GpuComputeJob>> m_inFlight;
    };
}
