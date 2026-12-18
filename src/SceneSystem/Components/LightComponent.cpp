#include "LightComponent.hpp"

#include <SceneSystem/Scene.hpp>
#include <SceneSystem/Node.hpp>
#include <Common/RenderData.hpp>
#include <Graphics/Debug/DebugDraw.hpp>

#ifdef _EDITOR
#include <ImGui/imgui.h>
#endif

namespace Droplet::Scene
{

	void LightComponent::RenderUIImpl()
	{
#ifdef _EDITOR
		/*ImGui::DragFloat("Red", &m_color.x, 0.05f, 0.0f, 1.0f);
		ImGui::DragFloat("Green", &m_color.y, 0.05f, 0.0f, 1.0f);
		ImGui::DragFloat("Blue", &m_color.z, 0.05f, 0.0f, 1.0f);*/

		ImGui::ColorEdit3("Color", &m_color.x);

		ImGui::DragFloat("Intensity", &m_intensity, 0.1f, 0.0f, FLT_MAX);
		if (m_lightType != LightType::Directional)
		{
			ImGui::DragFloat("Range", &m_range, 0.1f, 0.0f, FLT_MAX);
		}
		const char* lightTypes[] = {
			"Point Light",
			"Spot Light",
			"Directional Light"
		};

		int currentType = static_cast<int>(m_lightType);
		if (ImGui::Combo("Light Type", &currentType, lightTypes, 3))
		{
			m_lightType = static_cast<LightType>(currentType);
		}
		
		if (m_lightType == LightType::Spot)
		{
			ImGui::DragFloat("Inner Angle", &m_innerAngle, 0.1f, 0.0f, m_outerAngle - 0.1f, "%.1f", ImGuiSliderFlags_AlwaysClamp);
			
			ImGui::DragFloat("Outer Angle", &m_outerAngle, 0.1f, m_innerAngle + 0.1f, 89.0f,"%.1f", ImGuiSliderFlags_AlwaysClamp);
		}
		
#endif
	}

	glm::vec3 LightComponent::GetColor() const
	{
		return m_color;
	}
	
	void LightComponent::SetColor(const glm::vec3 p_color)
	{
		m_color = p_color;
	}
	
	float LightComponent::GetIntensity() const
	{
		return m_intensity;
	}

	void LightComponent::SetIntensity(const float p_intensity)
	{
		m_intensity = p_intensity;
	}

	float LightComponent::GetRange() const
	{
		return m_range;
	}

	void LightComponent::SetRange(const float p_range)
	{
		m_range = p_range;
	}

	float LightComponent::GetInnerAngle() const
	{
		return m_innerAngle;
	}

	void LightComponent::SetInnerAngle(const float p_innerAngle)
	{
		m_innerAngle = p_innerAngle;
	}

	float LightComponent::GetOuterAngle() const
	{
		return m_outerAngle;
	}

	void LightComponent::SetOuterAngle(const float p_outerAngle)
	{
		m_outerAngle = p_outerAngle;
	}

	void LightComponent::QueueRenderImpl()
	{
		glm::vec3 pos = GetOwner()->GetTransform().GetPosition(Transform::Space::World);
		glm::vec3 direction = GetOwner()->GetTransform().GetForward(Transform::Space::World);
		
		float innerCos = glm::cos(glm::radians(m_innerAngle));
		float outerCos = glm::cos(glm::radians(m_outerAngle));
		
		Common::LightData lightData{};
		lightData.colorAndIntensity = { m_color.r, m_color.g, m_color.b, m_intensity };
		lightData.positionAndRange = { pos.x, pos.y, pos.z, m_range };
		lightData.directionAndInnerCos = {direction.x, direction.y, direction.z, innerCos};
		lightData.outerCos = outerCos;
		lightData.type = static_cast<uint32_t>(m_lightType);
		GetOwner()->GetScene()->QueueLight(lightData);
	}

	nlohmann::json LightComponent::SerializeImpl()
	{
		nlohmann::json json;

		json["type"] = m_lightType;
		json["color"] = { m_color.r, m_color.g, m_color.b };
		
		json["intensity"] = m_intensity;
		json["range"] = m_range;
		json["innerAngle"] = m_innerAngle;
		json["outerAngle"] = m_outerAngle;

		return json;
	}

	void LightComponent::DeserializeImpl(const nlohmann::json p_compJson)
	{
		if (p_compJson.contains("type"))
		{
			m_lightType = p_compJson["type"];
		}
		if (p_compJson.contains("color"))
		{
			auto& color = p_compJson["color"];
			if (color.is_array() && color.size() == 3)
			{
				m_color.r = color[0].get<float>();
				m_color.g = color[1].get<float>();
				m_color.b = color[2].get<float>();
			}

		}

		if (p_compJson.contains("intensity"))
		{
			m_intensity = p_compJson["intensity"];
		}
		if (p_compJson.contains("range"))
		{
			m_range = p_compJson["range"];
		}
		if (p_compJson.contains("innerAngle"))
		{
			m_innerAngle = p_compJson["innerAngle"];
		}
		if (p_compJson.contains("outerAngle"))
		{
			m_outerAngle = p_compJson["outerAngle"];
		}

	}

}
