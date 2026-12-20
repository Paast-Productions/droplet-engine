#include "CanvasComponent.hpp"
#include <SceneSystem/Node.hpp>
#include <Core/Transform.hpp>
#include <SceneSystem/Components/UI/UIElementComponent.hpp>

using namespace Droplet::Scene;

CanvasComponent::CanvasComponent()
{
	SetUpdateWhilePaused(true);
}

void Droplet::Scene::CanvasComponent::SetSize(glm::vec2 p_size)
{
	if (m_lockSize)
	{
		return;
	}

	if (p_size == m_size)
	{
		return;
	}

	m_size = p_size;
	m_canvasDirty = true;
}

void Droplet::Scene::CanvasComponent::GatherElements(std::vector<CanvasElement> &p_element)
{
	auto owner = GetOwner();
	if (!owner) return;

	const glm::mat4 canvasWorld = owner->GetTransform().GetMatrix(Transform::Space::World);
	const glm::mat4 worldToCanvas = glm::inverse(canvasWorld);

	for (const auto child : owner->GetChildren())
	{
		GatherElements(p_element, child, worldToCanvas);
	}
}

void Droplet::Scene::CanvasComponent::GatherElements(std::vector<CanvasElement> &p_element, const std::shared_ptr<Node>& p_node,const glm::mat4& p_worldToCanvas)
{
	if (!p_node)
	{
		return;
	}

	auto element = p_node->GetUIElementComponent();

	if (element)
	{
		if (element->IsActiveSelf())
		{
			const glm::mat4 elementWorld = p_node->GetTransform().GetMatrix(Transform::Space::World);
			p_element.push_back({ .element = element, .localTransform = p_worldToCanvas * elementWorld });
		}
	}

	auto children = p_node->GetChildren();

	if (children.empty())
	{
		return;
	}
	for (const auto& child : children)
	{
		GatherElements(p_element, child, p_worldToCanvas);
	}

}

void Droplet::Scene::CanvasComponent::StartImpl()
{
	RebuildCanvas();
}

void Droplet::Scene::CanvasComponent::UpdateImpl()
{
	if (m_canvasDirty)
	{
		RebuildCanvas();
	}
}

void Droplet::Scene::CanvasComponent::RenderUIImpl()
{
#ifdef _EDITOR
	ImGui::Text("Canvas");
#endif
}

nlohmann::json Droplet::Scene::CanvasComponent::SerializeImpl()
{
	nlohmann::json json;

	json["size"] = { m_size.x,m_size.y };
	json["lockSize"] = m_lockSize;
	

	return json;
}

void Droplet::Scene::CanvasComponent::DeserializeImpl(const nlohmann::json p_compJson)
{
	if (p_compJson.contains("size")) m_size = { p_compJson["size"][0], p_compJson["size"][1] };
	if (p_compJson.contains("lockSize")) m_lockSize = p_compJson["lockSize"];

	RebuildCanvas();
}

void Droplet::Scene::CanvasComponent::RebuildCanvas()
{
	ZoneScoped;


	auto owner = GetOwner();
	if (!owner)
	{
		return;
	}
	const glm::mat4 worldToCanvas = glm::inverse(owner->GetTransform().GetMatrix(Transform::Space::World));

	struct QuadVertex
	{
		glm::vec3 position;
		glm::vec3 normal;
	};

	const float halfWidth = m_size.x / 2;
	const float halfHeight = m_size.y / 2;

	const std::array<QuadVertex, 6> vertices{
		{
			{{-halfWidth,halfHeight,0.0f}, {0,0,1}},
			{{halfWidth,halfHeight, 0.0f}, {0,0,1}},
			{{halfWidth,-halfHeight,0.0f}, {0,0,1}},

			{{-halfWidth,halfHeight,0.0f}, {0,0,1}},
			{{halfWidth,-halfHeight,0.0f}, {0,0,1}},
			{{-halfWidth,-halfHeight,0.0f}, {0,0,1}}
		}
	};

	const std::span<const std::byte> bytes = std::as_bytes(std::span<const QuadVertex>(vertices));

	m_canvasMesh = std::make_shared<const Common::DynamicMeshData>(Common::DynamicMeshData{
		.vertexStride = sizeof(QuadVertex),
		.attributes = {
			{.location = 0, .format = Common::VertexFormat::Float3, .offset = offsetof(QuadVertex, position)},
			{.location = 1, .format = Common::VertexFormat::Float3, .offset = offsetof(QuadVertex, normal)}
		},
		.vertexData = {bytes.begin(), bytes.end()},
		.indices = {}
	});

	m_bounds.SetExtents(glm::vec3{ halfWidth,halfHeight, 0.01f });

	GetTransform().MakePhysicsDirty();
	m_canvasDirty = false;
}


