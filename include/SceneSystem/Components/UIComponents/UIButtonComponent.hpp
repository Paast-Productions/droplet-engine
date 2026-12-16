#pragma once

#include <SceneSystem/Components/UIElementComponent.hpp>
#include <Resource/StaticResourceHandle.hpp>
#include <Resource/Types/Texture2DResource.hpp>
#include "GameInput.hpp"

#include <memory>
#include <string>
#include <string_view>

namespace Droplet::Scene
{

	class UIButtonComponent : public UIElementComponent
	{
	public:
		UIButtonComponent() = default;
		~UIButtonComponent() = default;

		[[nodiscard]] std::string_view GetTypeName() const override { return "UIButtonComponent"; }

		/// @brief Updates button press state from mouse input and raycasting.
		bool UpdateInteraction(Droplet::Mouse m_mouse);

		/// @brief Calculates raycasting against the button plane and local bounds.
		bool Raycast();

		/// @brief Gets the cursor position normalized to the game view rectangle or window.
		glm::vec2 GetCursorNormalize();


	protected:
		
		void StartImpl() override;
		void UpdateImpl() override;
		void RenderUIImpl() override;
		Common::RenderData GetRenderDataImpl() override;
		nlohmann::json SerializeImpl() override;
		void DeserializeImpl(const nlohmann::json p_compJson) override;
		void ActiveChangedImpl(const bool p_active) override;

	private:
		///@brief Adjust the scale of the UI element based on the size of the provided texture.
		void SetPressedGUID(GUID p_guid);

		///@brief Finds the nearest camera component in the parent hierarchy of the node that owns this button component.
		std::shared_ptr<CameraComponent> FindingCamera();

		bool ResolveOverlap(const glm::vec3 &p_hit);
		void CollectButtonsRecursive(std::shared_ptr<Node> owner, std::vector<std::shared_ptr<UIButtonComponent>>& buttons);

		glm::vec2 m_cursor = { 0,0 };
		StaticResourceHandle<Texture2DResource> m_texturePressed{};
		std::string m_texturePressedName;

		bool m_pressed = false;
		bool m_Invisble = false;
	};
}