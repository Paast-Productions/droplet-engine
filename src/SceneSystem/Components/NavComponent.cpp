#include "NavComponent.hpp"

#include <SceneSystem/Components/PodComponent.hpp>
#include <SceneSystem/Node.hpp>
#include <SceneSystem/Scene.hpp>


namespace Droplet::Scene
{
    void NavComponent::StartImpl()
    {
        auto scene = GetScene();
        
        m_podBehaviour = scene->GetBehaviour<Droplet::Scene::PodBehaviour>();
    }

    void NavComponent::SetTargetSceneName(
        const std::string &p_newTargetScene)
    {
        m_targetSceneName = p_newTargetScene;
        if (m_podBehaviour != nullptr)
        {
            m_podComponent = m_podBehaviour->GetPodInScene("BoatScene");
            m_podComponent.lock()->SetTargetSceneName(m_targetSceneName);
        }
    }
}