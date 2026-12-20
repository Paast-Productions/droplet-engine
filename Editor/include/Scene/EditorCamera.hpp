#pragma once
#include <vector>
#include <memory>
#include <ImGui/imgui.h>
#include <Common/RenderDesc.hpp>
#include <Common/Camera.hpp>
#include <Common/DrawLayer.hpp>

namespace Droplet::Editor::Scene
{
	/// @brief Represents a camera used in the editor for viewing and navigating the scene.
	class EditorCamera : public Common::Camera
	{
	public:
		EditorCamera();
		~EditorCamera();

		[[nodiscard]] Common::RenderTargetDesc &GetTarget() { return m_target; }
		void SetTarget(const Common::RenderTargetDesc &p_target) { m_target = p_target; }

		void SetDrawLayerMask(Common::DrawLayer p_mask) { m_drawLayerMask = p_mask; }
		[[nodiscard]] Common::DrawLayer GetDrawLayerMask() const { return m_drawLayerMask; }

		void SetPivot(const glm::vec3 &p_pivot) { m_pivot = p_pivot; }
		[[nodiscard]] const glm::vec3 &GetPivot() const { return m_pivot; }

		void SetPivotRadius(float p_radius) { m_pivotRadius = p_radius; }
		[[nodiscard]] float GetPivotRadius() const { return m_pivotRadius; }

	private:

		Droplet::Common::DrawLayer m_drawLayerMask = Droplet::Common::DrawLayer::All;

		/// @brief What the editor view renders into
		Common::RenderTargetDesc m_target {};

		glm::vec3 m_pivot{ 0.0f, 0.0f, 0.0f };
		float m_pivotRadius = 8.0f;
	};
}