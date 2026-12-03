#include "NavComponent.hpp"
#include "PodComponent.hpp"

namespace Droplet::Scene
{
    void NavComponent::ConstructImpl()
    {
        // Retrieve PodComponent from the appropriate node.
    }

    void NavComponent::SetTargetSceneName(
        const std::string &p_newTargetScene)
    {
        m_targetSceneName = p_newTargetScene;

        if (auto podComponent = m_podComponent.lock())
        {
            podComponent->SetTargetSceneName(m_targetSceneName);
        }
    }
}