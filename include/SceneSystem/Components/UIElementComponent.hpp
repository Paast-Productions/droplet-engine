#pragma once
#include <glm/vec4.hpp>
#include <SceneSystem/Component.hpp>
#include <Resource/ResourceManager.hpp>
#include <SceneSystem/Bounds/DefaultNodeBounds.hpp>

#include "CameraComponent.hpp"


namespace Droplet::Scene
{

	/// @brief Is the position of the textures pivot point
	/// The pivot point is used to shrink or size the texture from the pivot
	/// Pivot to the left and the texture will shrink from right side to the left
	enum class PivotPoint : uint8_t
	{
		BottomLeft,
		BottomCenter,
		BottomRight,

		CenterLeft,
		Center,
		CenterRight,

		TopLeft,
		TopCenter,
		TopRight
	};


	class UIElementComponent : public Component
	{
	public:
		UIElementComponent() = default;
		~UIElementComponent() = default;

		[[nodiscard]] std::string_view GetTypeName() const override { return "UIElementComponent"; }
		const std::string GetName() { return m_uiName; }
		
		///@brief Find the camera component in the parent hierarchy of the UI element's owner node.
		std::shared_ptr<CameraComponent> FindingCamera();

		void SetTextureGUID(GUID p_guid);
		void SetFlashTextureGUID(GUID p_guid);
		GUID GetTextureGUID() { return m_texture.GetGUID(); }
		GUID GetFlashTextureGUID() { return m_flashTexture.GetGUID(); }
		
		void SetFragmentShaderGUID(GUID p_guid);
		GUID GetFragmentShaderGUID() const { return m_fragmentShader.GetGUID(); }

		glm::vec2 GetSize() { return m_size; }
		void SetSize(glm::vec2 p_size);

		glm::vec2 GetScale() { return m_scale; }
		void SetScale(glm::vec2 p_scale);
		
		void SetFlashActive(bool p_active);
		
		glm::vec4 GetColor() const { return m_color; }
		void SetColor(glm::vec4 p_color) { m_color = p_color; };

		float GetEffectStrength() const { return m_effectStrength; }
		void SetEffectStrength(float p_strength) { m_effectStrength = p_strength; };
		
		PivotPoint GetPivotPoint() { return m_pivotPoint; }
		glm::vec2 GetPivotCoordinates(PivotPoint p_point);
		void SetPivotPoint(PivotPoint p_pivot);

		void SetUVRect(glm::vec2 p_uvMin, glm::vec2 p_uvMax);

		[[nodiscard]] bool HasBoundsOverride() const override { return true; }
		[[nodiscard]] const NodeBounds *GetBounds() const override { return &m_bounds; }
		
		void CropImage();
		void AdjustScaleToTextureSize(StaticResourceHandle<Texture2DResource> p_texture);

	protected:
		/// @brief Calls BuildUIQuad to build the dynamic mesh. 
		void StartImpl() override;
		/// @brief Updates the UI element's state. 
		void UpdateImpl() override;
		/// @brief Queues the UI element for rendering.
		void QueueRenderImpl() override;
		/// @brief Renders the UI element.
		void RenderUIImpl() override;
		///@brief Get the render data for the UI element.
		[[nodiscard]] Droplet::Common::RenderData GetRenderDataImpl() override;
	
		///@brief Serialize the UI element's state to JSON.
		nlohmann::json SerializeImpl() override;
		///@brief Deserialize the UI element's state from JSON.
		void DeserializeImpl(const nlohmann::json p_compJson) override;


	public: 
		//public variables 
		DefaultNodeBounds m_bounds{ glm::vec3(0.0f), glm::vec3(1.0f) };

	private:
		///@brief Build the dynamic mesh for the UI element.
		virtual void BuildUIQuad();

		bool m_quadDirty = true;

		std::string m_uiName = "None";

		//Texture related
		bool m_transparent = false;
		glm::vec2 m_size{1.0f,1.0f};
		glm::vec2 m_scale{1.0f,1.0f};
		glm::vec2 m_aspectRatioScale{ 1.0f,1.0f };

		glm::vec2 m_uvMin{ 0.0f,0.0f };
		glm::vec2 m_uvMax{ 1.0f,1.0f };
		PivotPoint m_pivotPoint = PivotPoint::CenterLeft;
		std::shared_ptr<const Common::DynamicMeshData> m_UIMesh{};

		StaticResourceHandle<Texture2DResource> m_texture{};
		std::string m_textureDisplayName;
		
		StaticResourceHandle<Texture2DResource> m_flashTexture{};
		std::string m_flashTextureDisplayName;
		
		bool m_flashActive = false;
		
		StaticResourceHandle<ShaderResource> m_fragmentShader{};
		std::string m_fragmentShaderDisplayName;
		
		glm::vec4 m_color{ 1.0f };
		float m_effectStrength{ 0.0f };
	};
}
