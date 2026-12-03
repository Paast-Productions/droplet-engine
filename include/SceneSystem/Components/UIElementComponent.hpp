#pragma once
#include <SceneSystem/Component.hpp>
#include <Resource/ResourceManager.hpp>
#include <SceneSystem/Bounds/DefaultNodeBounds.hpp>

namespace Droplet::Scene
{
	class UIElementComponent : public Component
	{
	public:
		struct Bounds
		{
			glm::vec2 min = { 0.0f, 0.0f };
			glm::vec2 max = { 0.0f, 0.0f };
		};

		struct ray3D
		{
			glm::vec3 origin;
			glm::vec3 ray;
		};

		UIElementComponent() = default;
		~UIElementComponent() = default;

		[[nodiscard]] std::string_view GetTypeName() const override { return "UIElementComponent"; }
		const std::string GetName() { return m_soundName; }

		bool IsPointInsideTriangle(glm::vec2 p_corner_a, glm::vec2 p_corner_b, glm::vec2 p_corner_c);
		bool IsPointInsideRectangle(glm::vec2 p_position, glm::vec2 p_size);
		bool IsPointInsideCircle(glm::vec2 p_position, float p_radius);
		
		glm::vec2 GetCursorNormalize();

		//glm::vec2 GetOrthoCursorPos();
		void SetTextureGUID(GUID p_guid);

		Bounds GetScreenToMesh(glm::vec2 min, glm::vec2 max);
		glm::vec2 GetSize() { return m_size; }
		void SetSize(glm::vec2 p_size);

		glm::vec2 GetScale() { return m_scale; }
		void SetScale(glm::vec2 p_scale);

		[[nodiscard]] bool HasBoundsOverride() const override { return true; }
		[[nodiscard]] const NodeBounds *GetBounds() const override { return &m_bounds; }
		
		void AdjustScaleToTextureSize(StaticResourceHandle<Texture2DResource> p_texture);

		glm::vec2 FindCentralMesh( glm::vec3 &p_worldPos);

		glm::vec2 raycast();
	protected:
		void StartImpl() override;
		void UpdateImpl() override;
		void QueueRenderImpl() override;
		void RenderUIImpl() override;

		[[nodiscard]] Droplet::Common::RenderData GetRenderDataImpl() override;

		nlohmann::json SerializeImpl() override;
		void DeserializeImpl(const nlohmann::json p_compJson) override;

	private:

		void BuildUIQuad();

		bool m_quadDirty = true;

		std::string m_soundName = "None";
		glm::vec2 m_cursor={0,0};
		
		bool m_pressed = false;

		DefaultNodeBounds m_bounds{ glm::vec3(0.0f), glm::vec3(1.0f) };

		//Texture related
		bool m_transparent = false;
		glm::vec2 m_size{1.0f,1.0f};
		glm::vec2 m_scale{1.0f,1.0f};
		glm::vec2 m_pivot{ 0.5f,0.5f };
		std::shared_ptr<const Common::DynamicMeshData> m_UIMesh{};

		StaticResourceHandle<Texture2DResource> m_texture{};
		std::string m_textureDisplayName;

		Common::Camera m_camera;
	};
}