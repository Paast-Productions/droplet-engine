/**
 * @file UIText.hpp
 * @brief Text in a canvas, positioned by its node's transform and aligned about that position
 */
#pragma once

#include <SceneSystem/Components/TextComponent.hpp>
#include <SceneSystem/UI/CanvasMesh.hpp>

#include <json/json.hpp>

#include <string_view>

namespace Droplet::Scene
{
    /// @brief Text positioned by its node's transform, with the text's alignment chosen about that position
    /// @details The text is laid out as a TextComponent. The node's position is the point the text lines up with, and
    ///          the alignment decides which part of the text sits on it. The node's transform is never changed. Put the
    ///          node under a CanvasComponent's node to place the text in that canvas. The text is not clipped or
    ///          wrapped, and it draws over every panel in its canvas. Text is not hit-tested, so it never blocks a click
    ///          on a button beneath it.
    class UIText : public TextComponent
    {
    public:
        [[nodiscard]] std::string_view GetTypeName() const override { return "UIText"; }

        /// @brief Sets which part of the text lines up with the node's position
        void SetAlignment(UI::HorizontalAlign p_horizontal, UI::VerticalAlign p_vertical)
        {
            m_horizontal = p_horizontal;
            m_vertical = p_vertical;
            MarkDirty();
        }
        [[nodiscard]] UI::HorizontalAlign GetHorizontalAlign() const { return m_horizontal; }
        [[nodiscard]] UI::VerticalAlign GetVerticalAlign() const { return m_vertical; }

    protected:
        [[nodiscard]] Common::RenderData GetRenderDataImpl() override;
        void RenderUIImpl() override;

        [[nodiscard]] nlohmann::json SerializeImpl() override;
        void DeserializeImpl(const nlohmann::json p_compJson) override;

    private:
        UI::HorizontalAlign m_horizontal = UI::HorizontalAlign::Center;
        UI::VerticalAlign m_vertical = UI::VerticalAlign::Middle;

		void UpdateBounds(bool p_hasGlyphs, const glm::vec2 &p_min, const glm::vec2 &p_max, int p_rows) override;
    };
}
