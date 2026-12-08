#pragma once
#include <SceneSystem/Behaviour.hpp>
#include <string_view>
#include <memory>
#include <vector>

namespace Droplet::Scene
{
    class Scene;
    class Node;
    class PodComponent;

    class PodBehaviour : public Behaviour
    {
    public:
        [[nodiscard]] std::string_view GetTypeName() override { return "PodBehaviour"; }

        [[nodiscard]] bool IsSingleton() override { return true; }

        void AddPodComponent(std::weak_ptr<PodComponent> p_podComponent);
		void RemovePodComponent(PodComponent *p_podComponent);

		std::weak_ptr<PodComponent> GetPodInScene(std::weak_ptr<Scene> p_scene) const;
		std::weak_ptr<PodComponent> GetPodInScene(const std::string &p_sceneName);

        std::shared_ptr<PodComponent> GetPodInSceneShared(const std::string &p_sceneName)
        {
            return GetPodInScene(p_sceneName).lock();
        }

		void BeginTransition(const std::string &p_targetSceneName, std::weak_ptr<Scene> p_currentScene);

        bool IsTransitioningToBoat() { return m_transitioningToBoat; };
        void SetTransitioningToBoat(bool p_value) { m_transitioningToBoat = p_value; };

        float GetTransitionTime() { return m_transitionTime; };
        float GetTransitionTimer() { return m_transitionTimer; };

    protected:
        
		void StartImpl() override;
		void PreUpdateImpl() override;
        void RenderUIImpl() override;

    private:
        std::vector<std::weak_ptr<PodComponent>> m_podComponents;

        std::weak_ptr<Scene> m_podScene;
        std::weak_ptr<Scene> m_targetScene;
        std::weak_ptr<Scene> m_pendingUnloadScene;

		float m_transitionTime = 5.5f;
		float m_transitionTimer = 0.0f;

        void LoadPodScene();

        bool m_transitioningToBoat = false;
    };
}