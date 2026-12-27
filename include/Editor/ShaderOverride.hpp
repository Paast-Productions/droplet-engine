#pragma once

#include <atomic>
#include <cstdint>

namespace Droplet::Editor::Graphics
{
	enum class RenderMode : std::uint8_t
	{
		Fill,
		Wireframe,
		Overdraw
	};

	/// @brief FragmentFlag is used to override the fragment shaders while in Editor mode.
	/// @details Only one shader can override each type at a time
	/// The shaders are simple and should Input/Output matching values to avoid validation errors.
	enum class FragmentFlag : std::uint32_t
	{
		None = 0,		// No flags set -> No shader overriding
		Basic = 1,		// Render objects with simple shading -> BaseFS
		Color = 2,		// Render only color
		Normal = 3,		// Render normals as color
		UV = 4,			// Render UV coordinates as color
		Depth = 5,		// Render depth from camera as color // Not implemented
		Light = 6		// Render only light brightness		 // Not implemented
	};

	/// @brief VertexFlag is used to override the fragment shaders while in Editor mode.
	/// @details Only one shader can override each type at a time
	/// The shaders are simple and should Input/Output matching values to avoid validation errors
	enum class VertexFlag : std::uint32_t
	{
		None = 0,		// No flags set -> No shader overriding
		Basic = 1		// Render objects with basic vertex shader -> BaseVS 
	};

	class ShaderOverride
	{
	public:
		ShaderOverride() = default;
		~ShaderOverride() = default;

		static void SetVertexFlag(VertexFlag p_vFlag) { m_vFlag = p_vFlag; }
		static void SetFragmentFlag(FragmentFlag p_fFlag) { m_fFlag = p_fFlag; }
		static void SetWireframe(bool p_wireframe) { SetRenderMode(p_wireframe, RenderMode::Wireframe); }
		static void SetOverdraw(bool p_overdraw) { SetRenderMode(p_overdraw, RenderMode::Overdraw); }

		[[nodiscard]] static VertexFlag GetVertexFlag() { return m_vFlag; }
		[[nodiscard]] static FragmentFlag GetFragmentFlag() { return m_fFlag;  }
		[[nodiscard]] static RenderMode GetRenderMode() { return m_renderMode.load(std::memory_order_relaxed); }
		[[nodiscard]] static bool GetWireframe() { return GetRenderMode() == RenderMode::Wireframe; }
		[[nodiscard]] static bool GetOverdraw() { return GetRenderMode() == RenderMode::Overdraw; }

	private:
		static void SetRenderMode(bool p_enabled, RenderMode p_mode)
		{
			if (p_enabled)
			{
				m_renderMode.store(p_mode, std::memory_order_relaxed);
				return;
			}

			RenderMode expected = p_mode;
			m_renderMode.compare_exchange_strong(expected, RenderMode::Fill, std::memory_order_relaxed);
		}

		static VertexFlag m_vFlag;
		static FragmentFlag m_fFlag;
		static std::atomic<RenderMode> m_renderMode;
	};
}
