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
		using namespace nlohmann;

		json compJson = json::object();
		json light = json::object();
		{
			light["type"] = m_lightType;
			light["color"] = { m_color.r, m_color.g, m_color.b };	
			light["intensity"] = m_intensity;
			light["range"] = m_range;
			light["innerAngle"] = m_innerAngle;
			light["outerAngle"] = m_outerAngle;
		}
		compJson["light"] = light;

		return compJson;
	}

	void LightComponent::DeserializeImpl(const nlohmann::json p_compJson)
	{
		using namespace nlohmann;
		// account for old files
		const json &lightJson = p_compJson.contains("light")
									? p_compJson["light"]
									: p_compJson;

		if(lightJson.contains("type"))
		{
			m_lightType = lightJson["type"].get<LightType>();
		}
		if (lightJson.contains("color"))
		{
			auto& jsonColor = lightJson["color"];
			if (jsonColor.is_array() &&
				jsonColor.size() == 3) {
				glm::vec3 color = {
					jsonColor[0].get<float>(),
					jsonColor[1].get<float>(),
					jsonColor[2].get<float>()};
				SetColor(color);
			}
		}
		if(lightJson.contains("intensity"))
		{
			SetIntensity(lightJson["intensity"].get<float>());
		}
		if(lightJson.contains("range"))
		{
			SetRange(lightJson["range"].get<float>());
		}
		if(lightJson.contains("innerAngle"))
		{
			SetInnerAngle(lightJson["innerAngle"].get<float>());
		}
		if(lightJson.contains("outerAngle"))
		{
			SetOuterAngle(lightJson["outerAngle"].get<float>());
		}
	}

}
