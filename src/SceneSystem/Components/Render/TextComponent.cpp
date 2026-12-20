#include "Render/TextComponent.hpp"

#include <Resource/ResourceManager.hpp>
#include <Engine/EngineFlags.hpp>
#include <SceneSystem/Node.hpp>
#include <SceneSystem/Scene.hpp>
#include <Editor/ResourceSlot.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "Text/TextLayout.hpp"

#ifdef _EDITOR
#include <ImGui/imgui_stdlib.h>
#endif

Droplet::Scene::TextComponent::TextComponent()
{
	SetUpdateWhilePaused(true);
	if (EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::EditorFlags))
	{
		ResourceManager &rsMan = ResourceManager::GetInstance();
		MetaEntry entry;
		
		if (rsMan.GetResourceMetaEntry("JetBrainsMono-Regular", entry))
		{
			SetFontGUID(entry.guid);
		}
	}
}

void Droplet::Scene::TextComponent::SetFontGUID(GUID p_guid)
{
	m_font = ResourceManager::GetInstance().LoadResource<FontResource>(p_guid);
	if (MetaEntry entry; ResourceManager::GetInstance().GetResourceMetaEntry(p_guid, entry))
	{
		m_fontDisplayName = entry.displayName;
	}
	
	m_glyphInstances.reset();
	m_textIsDirty = true;
}

void Droplet::Scene::TextComponent::SetText(const std::string &p_text)
{
	m_text = p_text;
	m_textIsDirty = true;
}

void Droplet::Scene::TextComponent::SetColorVec(const glm::vec4 &p_color)
{
	m_textColor = p_color;
}

void Droplet::Scene::TextComponent::SetColor(float p_r, float p_g, float p_b, float p_a)
{
	m_textColor = {p_r, p_g, p_b, p_a};
}

void Droplet::Scene::TextComponent::SetSize(float p_emSize)
{
	if (p_emSize > 0)
	{
		m_emSize = p_emSize;
		m_textIsDirty = true;
	}
}

void Droplet::Scene::TextComponent::StartImpl()
{
	SetRenderable();
}

void Droplet::Scene::TextComponent::UpdateImpl()
{
	if (!EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::InPlayMode))
		return;
	
	if (!IsActive())
		return;
	
	RebuildText();
}

void Droplet::Scene::TextComponent::EditorUpdateImpl()
{
	if (!EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::InEditor))
		return;
	
	if (!IsActive())
		return;
	
	RebuildText();
}

void Droplet::Scene::TextComponent::QueueRenderImpl()
{
	if (!m_font.IsReady() || m_textIsDirty || !m_glyphInstances || m_glyphInstances->empty())
		return;
	
	GetOwner()->GetScene()->QueueRenderable(shared_from_this());
}

void Droplet::Scene::TextComponent::RenderUIImpl()
{
#ifdef _EDITOR
	using namespace ImGui;
	
	auto PropertyRow = [](const char* p_label, const char* p_tooltip = nullptr)
	{
		TableNextRow();
		TableSetColumnIndex(0);
		
		AlignTextToFramePadding();
		TextUnformatted(p_label);
		
		if (p_tooltip && IsItemHovered())
			SetTooltip("%s", p_tooltip);
		
		TableSetColumnIndex(1);
	};
	
	auto ToggleButton = [](const char* p_label, const char* p_tooltip, bool p_selected, float p_width) -> bool
	{
		if (p_selected)
		{
			const ImVec4 active = GetStyleColorVec4(ImGuiCol_ButtonActive);
			
			PushStyleColor(ImGuiCol_Button, active);
			PushStyleColor(ImGuiCol_ButtonHovered, active);
		}
		
		const bool clicked = Button(p_label, ImVec2(p_width, 0.0f));
		
		if (p_selected)
			PopStyleColor(2);
		
		if (IsItemHovered())
			SetTooltip("%s", p_tooltip);
		
		return clicked && !p_selected;
	};
	
	auto ThreeChoices = [&](
		const char* p_id,
		const std::array<const char*, 3>& p_labels,
		const std::array<const char*, 3>& p_tooltips,
		int p_selected) -> int
	{
		PushID(this);
		
		const float spacing = GetStyle().ItemSpacing.x;
		const float availableWidth = GetContentRegionAvail().x;
		
		const float width = std::max(1.0f, (availableWidth - spacing * 2.0f) / 3.0f);
		
		int selection = p_selected;

		for (int i = 0; i < 3; ++i)
		{
			if (i > 0)
				SameLine();
			
			if (ToggleButton(p_labels[i], p_tooltips[i], p_selected == i, width))
			{
				selection = i;
			}
		}
		PopID();
		return selection;
	};
	
	PushID(this);
	
	TextUnformatted("Text");
	if (InputTextMultiline("##Text", &m_text, ImVec2(-FLT_MIN, GetTextLineHeight() * 5.0f)))
		m_textIsDirty = true;

	Spacing();
	SeparatorText("Appearance");
	
	
	if (BeginTable("TextAppearance", 2, ImGuiTableFlags_SizingStretchProp))
	{
		TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, 88.0f);
		TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);
		
		GUID newGUID = C_INVALID_GUID;
		std::string newName;
		
		if (ResourceSlot(
			"Font",
			m_font.GetGUID(),
			m_fontDisplayName,
			newGUID,
			newName,
			StaticResourceType::Font))
		{
			SetFontGUID(newGUID);
			m_fontDisplayName = newName;
		}
		
		PropertyRow("Size", "Font size in world units. 1 em corresponds " "to this value.");
		SetNextItemWidth(-FLT_MIN);
		
		if (DragFloat("##emSize", &m_emSize, 0.02f, 0.1f, 100.0f, "%.2f"))
		{
			m_emSize = std::max(m_emSize, 0.1f);
			m_textIsDirty = true;
		}
		
		PropertyRow("Color", "Text color and opacity,");
		ColorEdit4("##textColor", glm::value_ptr(m_textColor),
			ImGuiColorEditFlags_Float |
			ImGuiColorEditFlags_NoInputs |
			ImGuiColorEditFlags_AlphaBar |
			ImGuiColorEditFlags_AlphaPreviewHalf);
		
		EndTable();
	}
	
	Spacing();
	SeparatorText("Layout");
	
	if (BeginTable("TextLayout", 2, ImGuiTableFlags_SizingStretchProp))
	{
		TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, 88.0f);
		TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);
		
		PropertyRow("Spacing", "Character advance multiplier. " "1.0 is the font's normal spacing.");
		
		SetNextItemWidth(-FLT_MIN);
		
		if (DragFloat("##charSpace", &m_characterSpacingModifier, 0.01f, 0.1f, 20.0f, "%.2f"))
		{
			m_characterSpacingModifier = std::max(m_characterSpacingModifier, 0.1f);
			m_textIsDirty = true;
		}
		
		PropertyRow("Line height", "Multiplier for the distance between text baselines. " "1.0 uses the font's line metrics.");
		
		SetNextItemWidth(-FLT_MIN);
		
		if (DragFloat("##lineHeight", &m_lineHeightModifier, 0.01f, 0.1f, 20.0f, "%.2f"))
		{
			m_lineHeightModifier = std::max(m_lineHeightModifier, 0.1f);
			m_textIsDirty = true;
		}
		
		PropertyRow("Alignment", "How individual lines are aligned " "within the text block.");
		
		const int alignmentIndex =	m_alignment == Graphics::Text::TextAlignment::Left ? 0 :
									m_alignment == Graphics::Text::TextAlignment::Center ? 1 : 2;
		
		const int newAlignment = ThreeChoices(
			"Alignment",
			{
				ICON_LC_ALIGN_LEFT,
				ICON_LC_ALIGN_CENTER,
				ICON_LC_ALIGN_RIGHT
			},
			{
				"Align text left",
				"Center-align text",
				"Align text right"
			},
			alignmentIndex
		);
		
		if (newAlignment != alignmentIndex)
		{
			constexpr std::array values {
				Graphics::Text::TextAlignment::Left,
				Graphics::Text::TextAlignment::Center,
				Graphics::Text::TextAlignment::Right,
			};
			m_alignment = values[newAlignment];
			m_textIsDirty = true;
		}
		
		PropertyRow("Anchor X", "Where the node's local X origin lies " "relative to the complete text block.");
		
		const int anchorIndex =	m_anchorX == Graphics::Text::TextAlignment::Left ? 0 :
								m_anchorX == Graphics::Text::TextAlignment::Center ? 1 : 2;
		
		const bool narrow = GetContentRegionAvail().x < 190.0f;
		
		const int newAnchor = ThreeChoices(
			"AnchorX",
			narrow
			? std::array<const char*, 3>{"L", "C", "R"}
			: std::array<const char*, 3>{"Left", "Center", "Right"},
			{
				"Anchor the text block's left edge to the node",
				"Anchor the text block's center to the node",
				"Anchor the text block's right edge to the node"
			},
			anchorIndex
		);
		
		if (newAnchor != anchorIndex)
		{
			constexpr std::array values {
				Graphics::Text::TextAlignment::Left,
				Graphics::Text::TextAlignment::Center,
				Graphics::Text::TextAlignment::Right,
			};
			m_anchorX = values[newAnchor];
			m_textIsDirty = true;
		}
		
		EndTable();
	}
	PopID();
		
#endif
}

	Droplet::Common::RenderData Droplet::Scene::TextComponent::GetRenderDataImpl()
{
	if (m_textIsDirty) // TODO: This might not be necessary, it depends on the order of execution.
		RebuildText();
	
	Common::RenderData renderData{};
	
	renderData.textData = Common::TextData{
		.fontGUID = m_font.GetGUID(),
		.color = m_textColor,
		.glyphInstances = m_glyphInstances
	};
	
	renderData.transparent = true;
	
	return renderData;
}

nlohmann::json Droplet::Scene::TextComponent::SerializeImpl()
{
	nlohmann::json json = {
		{"fontGUID", GetFontGUID()},
		{"textColor", {
			m_textColor.r,
			m_textColor.g,
			m_textColor.b,
			m_textColor.a
		}},
		{"emSize", m_emSize},
		{"spacing", m_characterSpacingModifier},
		{"lineHeight", m_lineHeightModifier},
		{"alignment", m_alignment},
		{"anchor", m_anchorX},
		{"displayText", m_text}
	};
	
	return json;
}

void Droplet::Scene::TextComponent::DeserializeImpl(const nlohmann::json p_compJson)
{
	if (p_compJson.contains("fontGUID"))
	{
		SetFontGUID(p_compJson["fontGUID"].get<GUID>());
	}
	
	if (p_compJson.contains("textColor"))
	{
		const auto& color = p_compJson["textColor"];
		
		m_textColor = glm::vec4(
			color[0].get<float>(),
			color[1].get<float>(),
			color[2].get<float>(),
			color[3].get<float>()
		);
	}
	
	if (p_compJson.contains("emSize"))
	{
		m_emSize = p_compJson["emSize"].get<float>();
	}
	
	if (p_compJson.contains("spacing"))
	{
		m_characterSpacingModifier = p_compJson["spacing"].get<float>();
	}
	
	if (p_compJson.contains("lineHeight"))
	{
		m_lineHeightModifier = p_compJson["lineHeight"].get<float>();
	}
	
	if (p_compJson.contains("alignment"))
	{
		m_alignment = p_compJson["alignment"].get<Graphics::Text::TextAlignment>();
	}
	
	if (p_compJson.contains("anchor"))
	{
		m_anchorX = p_compJson["anchor"].get<Graphics::Text::TextAlignment>();
	}
	
	if (p_compJson.contains("displayText"))
	{
		m_text = p_compJson["displayText"].get<std::string>();
	}
	
	m_textIsDirty = true;
}

void Droplet::Scene::TextComponent::UpdateBounds(bool p_hasGlyphs, const glm::vec2& p_min, const glm::vec2& p_max)
{
	if (p_hasGlyphs)
	{
		constexpr float thickness = 0.001f;

		const glm::vec2 center =
			(p_min + p_max) * 0.5f;

		const glm::vec2 extents =
			(p_max - p_min) * 0.5f;

		m_bounds = DefaultNodeBounds{
			glm::vec3(center, 0.0f),
			glm::vec3(extents, thickness)
		};
	}
	else
	{
		// No drawable text.
		m_bounds = DefaultNodeBounds{
			glm::vec3(0.0f),
			glm::vec3(0.001f)
		};
	}
	
	if (GetOwner())
		GetOwner()->GetTransform().MakeDirty();
}

void Droplet::Scene::TextComponent::RebuildText()
{
	// A reloaded font has new glyphs: the layout is built again, once the new font is ready
	if (ResourceManager::GetInstance().GetRevision(m_font.GetGUID()) != m_fontRevision)
		m_textIsDirty = true;

	if (!m_textIsDirty || !m_font.IsReady())
		return;
	
	ZoneScopedN("Text / Rebuild")
	
	const FontResource* font = m_font.Get();
	
	if (!font)
		return;
	
	auto layout = Graphics::Text::BuildTextLayout(*font, m_text, m_emSize, m_alignment, m_anchorX, m_characterSpacingModifier, m_lineHeightModifier);
	
	bool hasGlyphs = !layout.instances.empty();
	UpdateBounds(hasGlyphs, layout.minBounds, layout.maxBounds);
	
	m_glyphInstances = std::make_shared<const std::vector<Common::GlyphInstance>>(std::move(layout.instances));
	
	m_textIsDirty = false;
	m_fontRevision = ResourceManager::GetInstance().GetRevision(m_font.GetGUID());
}

