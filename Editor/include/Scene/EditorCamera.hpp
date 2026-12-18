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

	private:

		Droplet::Common::DrawLayer m_drawLayerMask = Droplet::Common::DrawLayer::All;

		/// @brief What the editor view renders into
		Common::RenderTargetDesc m_target {};
	};
}