/**
 * @file UIText.cpp
 * @brief Text in a canvas, positioned by its node's transform and aligned about that position
 */
#include <SceneSystem/Components/UIText.hpp>

#include <SceneSystem/Scene.hpp>
#include <SceneSystem/Node.hpp>
#include <glm/glm.hpp>

#include <cstdint>
#include <memory>
#include <vector>

#ifdef _EDITOR
#include <ImGui/imgui.h>
#endif

using namespace Droplet;
using namespace Droplet::Scene;

Common::RenderData UIText::GetRenderDataImpl()
{
    Common::RenderData renderData = TextComponent::GetRenderDataImpl();

    // the glyphs are laid out about the node's position, so the aligned point is moved onto it
    const glm::vec2 shift = UI::AlignedOrigin(UI::CanvasRect{}, GetLayoutMin(), GetLayoutMax(), m_horizontal, m_vertical);
    if (shift == glm::vec2(0.0f) || !renderData.textData || !renderData.textData->glyphInstances)
    {
        return renderData;
    }

    // scaleBias holds each glyph's position in its zw components
    auto shifted = std::make_shared<std::vector<Common::GlyphInstance>>(*renderData.textData->glyphInstances);
    for (Common::GlyphInstance &glyph : *shifted)
    {
        glyph.scaleBias.z += shift.x;
        glyph.scaleBias.w += shift.y;
    }
    renderData.textData->glyphInstances = shifted;
    return renderData;
}

void UIText::RenderUIImpl()
{
#ifdef _EDITOR
    TextComponent::RenderUIImpl();

    ImGui::PushID(this);
    if (ImGui::BeginTable("UITextProps", 2, ImGuiTableFlags_SizingStretchProp))
    {
        ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, 80.0f);
        ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);

        int horizontal = static_cast<int>(m_horizontal);
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("Horizontal");
        ImGui::TableNextColumn();
        if (ImGui::Combo("##horizontal", &horizontal, "Left\0Center\0Right\0"))
        {
            m_horizontal = static_cast<UI::HorizontalAlign>(horizontal);
            MarkDirty();
        }

        int vertical = static_cast<int>(m_vertical);
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("Vertical");
        ImGui::TableNextColumn();
        if (ImGui::Combo("##vertical", &vertical, "Bottom\0Middle\0Top\0"))
        {
            m_vertical = static_cast<UI::VerticalAlign>(vertical);
            MarkDirty();
        }

        ImGui::EndTable();
    }
    ImGui::PopID();
#endif
}

nlohmann::json UIText::SerializeImpl()
{
    nlohmann::json json = TextComponent::SerializeImpl();
    json["horizontalAlign"] = static_cast<std::int32_t>(m_horizontal);
    json["verticalAlign"] = static_cast<std::int32_t>(m_vertical);
    return json;
}

void UIText::DeserializeImpl(const nlohmann::json p_compJson)
{
    TextComponent::DeserializeImpl(p_compJson);
    if (p_compJson.contains("horizontalAlign"))
    {
        m_horizontal = static_cast<UI::HorizontalAlign>(p_compJson["horizontalAlign"].get<std::int32_t>());
    }
    if (p_compJson.contains("verticalAlign"))
    {
        m_vertical = static_cast<UI::VerticalAlign>(p_compJson["verticalAlign"].get<std::int32_t>());
    }

    MarkDirty();
}

void Droplet::Scene::UIText::UpdateBounds(bool p_hasGlyphs, const glm::vec2 &p_min, const glm::vec2 &p_max, int p_rows)
{
    if (p_hasGlyphs)
    {
        constexpr float thickness = 0.001f;

        glm::vec2 center =
            (p_min + p_max) * 0.5f;

        glm::vec2 extents =
            (p_max - p_min) * 0.5f;

        if (m_horizontal == UI::HorizontalAlign::Center)
        {
            center.x -= extents.x;
        }
        else if (m_horizontal == UI::HorizontalAlign::Right)
        {
            center.x -= extents.x * 2.0f;
		}

        if (m_vertical == UI::VerticalAlign::Middle)
        {
            center.y -= extents.y;
        }
        else if (m_vertical == UI::VerticalAlign::Top)
        {
			center.y -= extents.y * 2.0f;
		}
        
		// HACK: Multi-line text is not aligned correctly.
		// This does not fix it, but gets it approximately right for now.
        if (p_rows > 1) 
        {
		    float lineHeight = (p_max.y - p_min.y) / static_cast<float>(p_rows);
            center.y += (float)(p_rows - 1) * lineHeight + lineHeight * 0.25f;
		}

        m_bounds = DefaultNodeBounds{
            glm::vec3(center, 0.0f),
            glm::vec3(extents, thickness)
        };

        m_layoutMin = p_min;
        m_layoutMax = p_max;
    }
    else
    {
        // No drawable text.
        m_bounds = DefaultNodeBounds{
            glm::vec3(0.0f),
            glm::vec3(0.001f)
        };
        m_layoutMin = glm::vec2(0.0f);
        m_layoutMax = glm::vec2(0.0f);
    }

    if (GetOwner())
        GetOwner()->GetTransform().MakePhysicsDirty();
}
