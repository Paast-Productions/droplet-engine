#include "NavComponent.hpp"

#include <SceneSystem/Components/PodComponent.hpp>
#include <SceneSystem/Node.hpp>
#include <SceneSystem/Scene.hpp>

namespace Droplet::Scene
{
    void NavComponent::ConstructImpl()
    {
        auto scene = GetScene();

        for (const auto &root : scene->GetRoots())
        {
            if (root->GetName() != "Pod")
                continue;

            m_podComponent = root->GetComponent<PodComponent>();
            break;
        }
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