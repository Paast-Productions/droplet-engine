#pragma once
#include <SceneSystem/Component.hpp>
#include <SceneSystem/Bounds/DefaultNodeBounds.hpp>
#include "RenderData.hpp"
#include <Resource/StaticResourceHandle.hpp>
#include <Resource/Types/Texture2DResource.hpp>

namespace Droplet::Scene
{
	class UIElementComponent;

	struct CanvasElement
	{
		std::shared_ptr<UIElementComponent> element;
		glm::mat4 localTransform;
	};

	struct CanvasDrawItem
	{
		Common::RenderData data;
		glm::mat4 transform;
	};

	class CanvasComponent : public Component
	{
	public:
		CanvasComponent() = default;
		~CanvasComponent() = default;


		[[nodiscard]] std::string_view GetTypeName() const override
		{
			return "CanvasComponent";
		}

		glm::vec2 GetSize() { return m_size; }
		void SetSize(glm::vec2 p_size);

		bool IsSizeLocked() { return m_lockSize; }
		void SetSizeLock(bool p_locked) { m_lockSize = p_locked; }

		void GatherElements(std::vector<CanvasElement>& p_element);
		void GatherElements(std::vector<CanvasElement>& p_element,const std::shared_ptr<Node>& p_owner, const glm::mat4& p_worldToCanvas);

		[[nodiscard]] bool HasBoundsOverride() const override { return true; }
		[[nodiscard]] const NodeBounds* GetBounds() const override { return &m_bounds; }

	protected:
		
		void StartImpl() override;
		void UpdateImpl() override;
		void RenderUIImpl() override;

		nlohmann::json SerializeImpl() override;
		void DeserializeImpl(const nlohmann::json p_compJson) override;


	private:
		
		void RebuildCanvas();

		glm::vec2 m_size{ 1920.0f * 0.01f,1080.0f * 0.01f };
		bool m_lockSize = false;
		bool m_canvasDirty = true;
		//Used to sort the drawing order, background behind the foreground
		int32_t m_sortingOrder = 0;
		std::shared_ptr<const Common::DynamicMeshData> m_canvasMesh{};
		DefaultNodeBounds m_bounds{ glm::vec3(0.0f),glm::vec3(0.0f) };

	};
}

