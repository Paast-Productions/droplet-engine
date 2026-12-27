#include "Graphics/RenderSettings.hpp"

#include <IconFontCppHeaders/IconsLucide.h>

#include <ImGui/imgui.h>
#include <ImGui/imgui_stdlib.h>
#include <ShaderOverride.hpp>

using namespace Droplet::Editor::Graphics;

float RenderSettings::m_clearColor[3] = {0,0,0};

void RenderSettings::InitImpl()
{
	SetName("Render Settings");

    ShaderOverride::SetVertexFlag((VertexFlag)EditorConfig::LoadUint("RenderSettings.VertexFlag", (unsigned int)VertexFlag::None));
    ShaderOverride::SetFragmentFlag((FragmentFlag)EditorConfig::LoadUint("RenderSettings.FragmentFlag", (unsigned int)FragmentFlag::None));

	glm::vec3 clearColor = EditorConfig::LoadVec3("RenderSettings.ClearColor", glm::vec3(0.0f, 0.0f, 0.0f));
	m_clearColor[0] = clearColor.r;
    m_clearColor[1] = clearColor.g;
	m_clearColor[2] = clearColor.b;

    Droplet::Editor::Scene::EditorCamera &editorCamera = m_editorContext->GetEditorCamera();
    editorCamera.SetFOV(EditorConfig::LoadFloat("RenderSettings.FOV", 75.0f));
    editorCamera.SetClearColor3(m_clearColor[0], m_clearColor[1], m_clearColor[2]);
}

void RenderSettings::RenderImpl()
{
    using namespace ImGui;

    //Get current scene
    std::shared_ptr<Droplet::Scene::Scene> scene = m_editorContext->GetActiveScene().lock();
    Droplet::Editor::Scene::EditorCamera &editorCamera = m_editorContext->GetEditorCamera();

    SeparatorText("Shader Overrides");

    VertexFlag vFlag = ShaderOverride::GetVertexFlag();
    FragmentFlag fFlag = ShaderOverride::GetFragmentFlag();

    SeparatorText("Vertex Shader");

    PushID(0);
    for (int i = 0; i < IM_ARRAYSIZE(m_vertexOptions); i++) {
        RadioButton(m_fragmentOptions[i].c_str(), (int *)&vFlag, i);
    }
    PopID();

    SeparatorText("Fragment Shader");

    PushID(1);
    for (int i = 0; i < IM_ARRAYSIZE(m_fragmentOptions); i++) {
        RadioButton(m_fragmentOptions[i].c_str(), (int *)&fFlag, i);
    }
    PopID();

    ShaderOverride::SetVertexFlag(vFlag);
    ShaderOverride::SetFragmentFlag(fFlag);

    SeparatorText("Rasterization");

    bool wireframe = ShaderOverride::GetWireframe();
    if (Checkbox("Wireframe", &wireframe))
    {
        ShaderOverride::SetWireframe(wireframe);
    }

    bool overdraw = ShaderOverride::GetOverdraw();
    if (Checkbox("Overdraw Visualization", &overdraw))
    {
        ShaderOverride::SetOverdraw(overdraw);
    }

    SeparatorText("Clear Color");

    ImGuiColorEditFlags colorEdiFlags =
        ImGuiColorEditFlags_NoSmallPreview |
        ImGuiColorEditFlags_NoTooltip |
        ImGuiColorEditFlags_NoLabel |
        ImGuiColorEditFlags_NoSidePreview |
        ImGuiColorEditFlags_NoAlpha |
        ImGuiColorEditFlags_PickerHueBar;

    glm::vec4 color = editorCamera.GetClearColor();

    m_clearColor[0] = color.r;
    m_clearColor[1] = color.g;
    m_clearColor[2] = color.b;

    ColorPicker3("Background Color", m_clearColor, colorEdiFlags);
    SameLine();

    PushID(0);
    if (Button("Reset")) {
        m_clearColor[0] = 0.0f;
        m_clearColor[1] = 0.0f;
        m_clearColor[2] = 0.0f;
    }
    PopID();

    SeparatorText("Field of View");

    float fov = editorCamera.GetFOV();

    SliderFloat("##fovSlider", &fov, 20.0f, 120.0f);
    SameLine();

    PushID(1);
    if (Button("Reset")) {
        fov = 75.0f;
    }
    PopID();

    editorCamera.SetFOV(fov);
    editorCamera.SetClearColor3(m_clearColor[0], m_clearColor[1], m_clearColor[2]);

	EditorConfig::StoreUint("RenderSettings.VertexFlag", (unsigned int)vFlag);
	EditorConfig::StoreUint("RenderSettings.FragmentFlag", (unsigned int)fFlag);
	EditorConfig::StoreVec3("RenderSettings.ClearColor", glm::vec3(m_clearColor[0], m_clearColor[1], m_clearColor[2]));
}
