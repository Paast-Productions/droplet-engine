#pragma once
#include <SceneSystem/Component.hpp>
#include <Resource/ResourceManager.hpp>
#include "Transform.hpp"

#include "GameInput.hpp"
#include "Camera.hpp"

namespace Droplet::Scene
{
	class UIComponent : public Component
	{
	public:
		UIComponent();
		~UIComponent() = default;

		[[nodiscard]] std::string_view GetTypeName() const override { return "UIComponent"; }
		const std::string GetName() { return m_soundName; }

		bool IsPointInsideTriangle(glm::vec2 p_corner_a, glm::vec2 p_corner_b, glm::vec2 p_corner_c);
		bool IsPointInsideRectangle(/*glm::vec2 p_curser,*/ glm::vec2 p_position, glm::vec2 p_size);
		bool IsPointInsideCircle(glm::vec2 p_position, float p_radius);
		
		//Get
		glm::vec2 GetCursorNormalize();

		glm::vec2 WorldToScreen01(const glm::vec3& p_worldPos, const glm::mat4& p_view, const glm::mat4& p_projection);
		glm::vec2 WorldScreenForUI();

		void DynamicWorldToScreen(glm::vec2 &outMin, glm::vec2 &outMax);
		glm::vec2 DynamicWorldScreenForUI();

		glm::vec4 GetGameViewRect() { return GameInput::Get().GetGameViewRect(); };


		//set
		void UIComponent::SetCurser(glm::vec2 p_curser) { m_cursor = p_curser; };

		//TODO more relevent functions 



	protected:
		void UpdateImpl() override;
		void QueueRenderImpl() override;
		void RenderUIImpl() override;

		[[nodiscard]] Droplet::Common::RenderData GetRenderDataImpl() override;


		void SetTextureGUID(GUID p_guid);

		nlohmann::json SerializeImpl() override;
		void DeserializeImpl(nlohmann::json p_compJson) override;

	private:

		void BuildUIQuad();

		std::string m_soundName = "None";
		glm::vec2 m_cursor={0,0};
		
		bool m_pressed = false;

		//Texture related
		bool m_transparent = false;
		glm::vec2 m_size{};
		std::shared_ptr<const Common::DynamicMeshData> m_UIMesh{};
		StaticResourceHandle<Texture2DResource> m_texture{};
		std::string m_textureDisplayName;
		Common::Camera m_camera;
	};
}



