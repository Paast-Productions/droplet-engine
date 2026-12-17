#pragma once

#include <SceneSystem/Component.hpp>
#include <string>
#include <string_view>
#include <SceneSystem/Behaviours/PodBehaviour.hpp>

namespace Droplet::Scene
{
    class PodComponent;

    class NavComponent : public Component
    {
    public:
        [[nodiscard]] std::string_view GetTypeName() const override
        {
            return "NavComponent";
        }

        void SetTargetSceneName(const std::string &p_newTargetScene);

        [[nodiscard]] const std::string &GetTargetSceneName() const
        {
            return m_targetSceneName;
        }

    protected:
        void StartImpl() override;
        //void RenderUIImpl() override;

    private:
        std::weak_ptr<PodComponent> m_podComponent;
        std::shared_ptr<PodBehaviour> m_podBehaviour;
        std::string m_targetSceneName = "";
    };
}