#pragma once

#include <SceneSystem/Component.hpp>

namespace Droplet::Scene
{
    enum class LightType : uint32_t
    {
        Point = 0,
        Spot = 1,
        Directional = 2,
    };
        
    class LightComponent : public Component
    {
    public:
        LightComponent() = default;

        std::string_view GetTypeName() const override { return "LightComponent"; }
        
        void SetLightType(LightType p_lightType);
        [[nodiscard]] LightType GetLightType() const { return m_lightType; }
        
        void SetColor(glm::vec3 p_color) { m_color = glm::clamp(p_color, glm::vec3(0.0f), glm::vec3(1.0f)); }
        [[nodiscard]] glm::vec3 GetColor() const  { return m_color; }
        
        void SetRange(float p_range) { m_range = std::clamp(p_range, 0.0f, std::numeric_limits<float>::max()); }
        [[nodiscard]] float GetRange() const { return m_range; }
        
        void SetIntensity(float p_intensity) { m_intensity = std::clamp(p_intensity, 0.0f, std::numeric_limits<float>::max()); }
        [[nodiscard]] float GetIntensity() const { return m_intensity; }
        
        void SetInnerAngle(float p_innerAngle) { m_innerAngle = std::clamp(p_innerAngle, 0.0f, 360.0f); }
        float GetInnerAngle() const { return m_innerAngle; }
        
        void SetOuterAngle(float p_outerAngle) { m_outerAngle = std::clamp(p_outerAngle, 0.0f, 360.0f); }
        float GetOuterAngle() const { return m_outerAngle; }
        

    protected:
        void QueueRenderImpl() override;
        void RenderUIImpl() override;
        void EditorUpdateImpl() override;

        nlohmann::json SerializeImpl() override;

        void DeserializeImpl([[maybe_unused]] const nlohmann::json p_compJson) override;

    private:
        LightType m_lightType{ LightType::Point };
        
        glm::vec3 m_color{ 1.0f };
        float m_intensity{ 5.0f };
        float m_range{ 20.0f };
        
        float m_innerAngle{20.0f};
        float m_outerAngle{30.0f};
        
    };
}
