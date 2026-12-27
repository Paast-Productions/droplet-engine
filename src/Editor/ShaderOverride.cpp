#include "ShaderOverride.hpp"

using namespace Droplet::Editor::Graphics;


VertexFlag ShaderOverride::m_vFlag = VertexFlag::None;
FragmentFlag ShaderOverride::m_fFlag = FragmentFlag::None;
std::atomic<RenderMode> ShaderOverride::m_renderMode = RenderMode::Fill;
