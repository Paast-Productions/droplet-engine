#pragma once

#include <SceneSystem/Components/UIElementComponent.hpp>
#include <Resource/StaticResourceHandle.hpp>
#include <Resource/Types/Texture2DResource.hpp>

#include <glm/glm.hpp>
#include <memory>
#include <string>
#include <string_view>

namespace Droplet::Scene
{
	class CameraComponent;

	class UIButtonComponent : public UIElementComponent
	{
	public:
		[[nodiscard]] std::string_view GetTypeName() const override { return "UIButtonComponent"; }

		/// @brief Updates button press state from mouse input and raycasting.
		bool UpdateInteraction();

		/// @brief Calculates raycasting against the button plane and local bounds.
		bool Raycast();

		/// @brief Gets the cursor position normalized to the game view rectangle or window.
		glm::vec2 GetCursorNormalize();



	protected:
		void StartImpl() override;
		void UpdateImpl() override;
		void RenderUIImpl() override;
		Common::RenderData GetRenderDataImpl() override;
		///@brief Adjust the scale of the UI element based on the size of the provided texture.
		void SetPressedGUID(GUID p_guid);
		nlohmann::json SerializeImpl() override;
		void DeserializeImpl(const nlohmann::json p_compJson) override;

	private:
		std::shared_ptr<CameraComponent> FindingCamera();

		//Texture related
		bool m_transparent = false;
		glm::vec2 m_size{ 1.0f,1.0f };
		glm::vec2 m_scale{ 1.0f,1.0f };
		glm::vec2 m_pivot{ 0.0f,0.0f };

		glm::vec2 m_aspectRatioScale{ 1.0f,1.0f };

		glm::vec2 m_uvMin{ 0.0f,0.0f };
		glm::vec2 m_uvMax{ 1.0f,1.0f };
		PivotPoint m_pivotPoint = PivotPoint::CenterLeft;
		std::shared_ptr<const Common::DynamicMeshData> m_UIMesh{};

		StaticResourceHandle<Texture2DResource> m_texture{};
		StaticResourceHandle<Texture2DResource> m_texturePressed{};
		std::string m_textureDisplayName;
		std::string m_texturePressedName;

		bool m_pressed = false;
	};
}