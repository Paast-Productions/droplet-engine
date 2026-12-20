#include <Compute/ComputeSystem.hpp>

#include <stdexcept>

namespace Droplet::Compute
{
    namespace
    {
        ComputeSystem *s_boundSystem{nullptr};
    }

    ComputeSystem &ComputeSystem::GetInstance()
    {
        if (!s_boundSystem)
        {
            throw std::logic_error("No compute system is bound");
        }
        return *s_boundSystem;
    }

    void ComputeSystem::Bind(ComputeSystem *p_system) noexcept
    {
        s_boundSystem = p_system;
    }
}
