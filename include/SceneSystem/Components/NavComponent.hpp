#pragma once

#include <SceneSystem/Component.hpp>
#include <string>
#include <string_view>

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
        void ConstructImpl() override;
        //void RenderUIImpl() override;

    private:
        std::weak_ptr<PodComponent> m_podComponent;
        std::string m_targetSceneName = "";
    };
}