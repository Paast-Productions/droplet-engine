/// @file ComputeSystem.hpp
/// @brief Compute shader jobs for components: dispatch without waiting, then poll with IsComplete or block with
///        WaitUntilComplete. The engine binds the GPU implementation (Vulkan::GpuCompute).
/// @details Main thread only. A job owns its buffers, so it can be dropped at any time; the system keeps a job
///          alive until the GPU has finished it.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace Droplet
{
    class ShaderResource;
}

namespace Droplet::Compute
{
    /// Storage buffers a dispatch can bind, at set 0 bindings 0 to MAX_BINDINGS - 1.
    inline constexpr std::uint32_t MAX_BINDINGS = 8;

    /// Push constant bytes a dispatch can pass.
    inline constexpr std::uint32_t MAX_PUSH_CONSTANT_BYTES = 128;

    /// @brief A storage buffer bound to the shader at `binding`.
    struct BufferBinding
    {
        std::uint32_t binding{0};           ///< [[vk::binding(binding, 0)]] in the shader
        std::uint64_t size{0};              ///< bytes; a non-zero multiple of 4
        std::vector<std::byte> initialData; ///< copied to the start of the buffer (a multiple of 4 bytes); the rest is zero
        bool readback{false};               ///< copied back for ComputeJob::GetResult
    };

    /// @brief What to run: a compute shader, its work groups, buffers and push constants.
    struct DispatchDesc
    {
        /// Compute shader asset. Its SPIR-V entry point is "main". Copied into the pipeline on dispatch, so it only has
        /// to live until Dispatch returns.
        const ShaderResource* shader{nullptr};
        std::array<std::uint32_t, 3> groupCount{1, 1, 1};
        std::vector<BufferBinding> buffers;
        std::vector<std::byte> pushConstants; ///< at most MAX_PUSH_CONSTANT_BYTES
        std::string name{"Compute job"};      ///< zone name in Tracy's GPU timeline; copied while the job is recorded
    };

    /// @brief One dispatch in flight or finished. Returned by ComputeSystem::Dispatch.
    class ComputeJob
    {
    public:
        virtual ~ComputeJob() = default;

        /// @return true once the GPU has finished the job. Does not block.
        [[nodiscard]] virtual bool IsComplete() = 0;

        /// @brief Blocks the calling thread until the GPU has finished the job.
        virtual void WaitUntilComplete() = 0;

        /// @return The contents of the readback buffer bound at `binding`.
        /// @throws std::logic_error if the job has not been seen complete by IsComplete or WaitUntilComplete
        /// @throws std::invalid_argument if no buffer at `binding` was marked readback
        [[nodiscard]] virtual std::span<const std::byte> GetResult(std::uint32_t binding) const = 0;
    };

    /// @brief Runs compute jobs. GetInstance returns the bound system, set by the engine on startup.
    class ComputeSystem
    {
    public:
        virtual ~ComputeSystem() = default;

        /// @return The bound system.
        /// @throws std::logic_error if no system is bound
        [[nodiscard]] static ComputeSystem& GetInstance();

        /// @brief Sets the system GetInstance returns. nullptr unbinds it.
        static void Bind(ComputeSystem* p_system) noexcept;

        /// @brief Records and submits the job, then returns without waiting for the GPU.
        /// @throws std::invalid_argument if the description is invalid (no shader, bad bindings, sizes or push constants)
        /// @throws std::runtime_error if the shader cannot be turned into a pipeline
        [[nodiscard]] virtual std::shared_ptr<ComputeJob> Dispatch(const DispatchDesc& p_desc) = 0;

        /// @brief Drops the system's references to jobs the GPU has finished. Call once per engine update.
        virtual void Update() = 0;
    };
}
