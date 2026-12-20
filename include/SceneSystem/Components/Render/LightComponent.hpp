#pragma once

#include <SceneSystem/Component.hpp>

namespace Droplet::Scene
{
    class LightComponent : public Component
    {
    public:
        enum class LightType : std::uint32_t
        {
            Point = 0,
            Spot = 1,
            Directional = 2,
        };
        
        LightComponent() = default;

        std::string_view GetTypeName() const override { return "LightComponent"; }
        [[nodiscard]] std::string_view GetIcon() const override { return ICON_LC_LIGHTBULB; }

        /// @brief Gets the amount of damage per second, only used in Lua scripts
        /// @return The amount of damage
        [[nodiscard]] glm::vec3 GetColor() const;
        void SetColor(glm::vec3 p_color);
        
        [[nodiscard]] float GetIntensity() const;
        void SetIntensity(float p_intensity);
        
        [[nodiscard]] float GetRange() const;
        void SetRange(float p_range);
        
        [[nodiscard]] float GetInnerAngle() const;
        void SetInnerAngle(float p_innerAngle);
        
        [[nodiscard]] float GetOuterAngle() const;
        void SetOuterAngle(float p_outerAngle);
        
        void QueueRenderImpl();

    protected:
        void RenderUIImpl() override;

        nlohmann::json SerializeImpl() override;

        void DeserializeImpl([[maybe_unused]] const nlohmann::json p_compJson) override;

    private:
        LightType m_lightType{ LightType::Point };
        
        glm::vec3 m_color{ 1.0f };
        float m_intensity{ 1.0f };
        float m_range{ 20.0f };
        
        float m_innerAngle{20.0f};
        float m_outerAngle{30.0f};

    };
}
