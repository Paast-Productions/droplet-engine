#include "UIBindings.hpp"
#include "LuaBindings.hpp"

#include <SceneSystem/Components/CanvasComponent.hpp>
#include <SceneSystem/Components/UIElementComponent.hpp>
#include <SceneSystem/Components/UIPanelComponent.hpp>
#include <SceneSystem/Components/UIButtonComponent.hpp>
#include <SceneSystem/Components/UIScriptButton.hpp>
#include <SceneSystem/Components/UIText.hpp>
#include <SceneSystem/Node.hpp>
#include <SceneSystem/UI/CanvasMesh.hpp>

#include <string>

using namespace Droplet::Scene;
using namespace Droplet::Script;
using Bindings::LuaBindings;

namespace
{
	void RegisterAlignEnums(sol::state_view p_luaState)
	{
		p_luaState.new_enum<UI::HorizontalAlign>(
			"HorizontalAlign",
			{
				{ "Left", UI::HorizontalAlign::Left },
				{ "Center", UI::HorizontalAlign::Center },
				{ "Right", UI::HorizontalAlign::Right }
			}
		);

		p_luaState.new_enum<UI::VerticalAlign>(
			"VerticalAlign",
			{
				{ "Bottom", UI::VerticalAlign::Bottom },
				{ "Middle", UI::VerticalAlign::Middle },
				{ "Top", UI::VerticalAlign::Top }
			}
		);

		LuaEnumDefinition horizontal;
		horizontal.name = "HorizontalAlign";
		horizontal.flags = {
			{ "Left", static_cast<std::size_t>(UI::HorizontalAlign::Left) },
			{ "Center", static_cast<std::size_t>(UI::HorizontalAlign::Center) },
			{ "Right", static_cast<std::size_t>(UI::HorizontalAlign::Right) }
		};
		LuaBindings::PushLuaEnumDefinition(horizontal);

		LuaEnumDefinition vertical;
		vertical.name = "VerticalAlign";
		vertical.flags = {
			{ "Bottom", static_cast<std::size_t>(UI::VerticalAlign::Bottom) },
			{ "Middle", static_cast<std::size_t>(UI::VerticalAlign::Middle) },
			{ "Top", static_cast<std::size_t>(UI::VerticalAlign::Top) }
		};
		LuaBindings::PushLuaEnumDefinition(vertical);
	}

	void RegisterCanvas(sol::state_view p_luaState)
	{
		p_luaState.new_usertype<CanvasComponent>(
			"CanvasComponent",
			"GetSize", &CanvasComponent::GetSize,
			"SetSize", &CanvasComponent::SetSize,
			"FindElementAtPoint", &CanvasComponent::FindElementAtPoint,
			"PressCanvasAtPoint", &CanvasComponent::PressCanvasAtPoint,
			"ReleaseCanvasAtPoint", &CanvasComponent::ReleaseCanvasAtPoint,
			"ClickCanvasAtPoint", &CanvasComponent::ClickCanvasAtPoint
		);

		LuaClassDefinition classDef;
		classDef.name = "CanvasComponent";
		classDef.functions = {
			{"GetSize", "Vec2", {}},
			{"SetSize", "void", {{"size", "Vec2"}}},
			{"FindElementAtPoint", "UIElementComponent", {{"point", "Vec2"}}},
			{"PressCanvasAtPoint", "boolean", {{"point", "Vec2"}}},
			{"ReleaseCanvasAtPoint", "boolean", {{"point", "Vec2"}}},
			{"ClickCanvasAtPoint", "boolean", {{"point", "Vec2"}}}
		};
		LuaBindings::PushLuaClassDefinition(classDef);
	}

	void RegisterElement(sol::state_view p_luaState)
	{
		p_luaState.new_usertype<UIElementComponent>(
			"UIElementComponent",
			"GetTypeName", [](const UIElementComponent &p_element)
			{
				return std::string(p_element.GetTypeName());
			},
			"GetOwner", &UIElementComponent::GetOwner
		);

		LuaClassDefinition classDef;
		classDef.name = "UIElementComponent";
		classDef.functions = {
			{"GetTypeName", "string", {}},
			{"GetOwner", "Node", {}}
		};
		LuaBindings::PushLuaClassDefinition(classDef);
	}

	void RegisterPanel(sol::state_view p_luaState)
	{
		p_luaState.new_usertype<UIPanelComponent>(
			"UIPanelComponent",
			sol::base_classes, sol::bases<UIElementComponent>(),
			"SetColor", &UIPanelComponent::SetColor,
			"GetColor", &UIPanelComponent::GetColor
		);

		LuaClassDefinition classDef;
		classDef.name = "UIPanelComponent";
		classDef.parent = "UIElementComponent";
		classDef.functions = {
			{"SetColor", "void", {{"color", "Vec4"}}},
			{"GetColor", "Vec4", {}}
		};
		LuaBindings::PushLuaClassDefinition(classDef);
	}

	void RegisterButton(sol::state_view p_luaState)
	{
		p_luaState.new_usertype<UIButtonComponent>(
			"UIButtonComponent",
			sol::base_classes, sol::bases<UIElementComponent>(),
			"SetInteractable", &UIButtonComponent::SetInteractable,
			"IsInteractable", &UIButtonComponent::IsInteractable,
			"IsPressed", &UIButtonComponent::IsPressed,
			"SetNormalColor", &UIButtonComponent::SetNormalColor,
			"GetNormalColor", &UIButtonComponent::GetNormalColor,
			"SetPressedColor", &UIButtonComponent::SetPressedColor,
			"GetPressedColor", &UIButtonComponent::GetPressedColor,
			"SetDisabledColor", &UIButtonComponent::SetDisabledColor,
			"GetDisabledColor", &UIButtonComponent::GetDisabledColor
		);

		LuaClassDefinition classDef;
		classDef.name = "UIButtonComponent";
		classDef.parent = "UIElementComponent";
		classDef.functions = {
			{"SetInteractable", "void", {{"interactable", "boolean"}}},
			{"IsInteractable", "boolean", {}},
			{"IsPressed", "boolean", {}},
			{"SetNormalColor", "void", {{"color", "Vec4"}}},
			{"GetNormalColor", "Vec4", {}},
			{"SetPressedColor", "void", {{"color", "Vec4"}}},
			{"GetPressedColor", "Vec4", {}},
			{"SetDisabledColor", "void", {{"color", "Vec4"}}},
			{"GetDisabledColor", "Vec4", {}}
		};
		LuaBindings::PushLuaClassDefinition(classDef);
	}

	void RegisterScriptButton(sol::state_view p_luaState)
	{
		p_luaState.new_usertype<UIScriptButton>(
			"UIScriptButton",
			sol::base_classes, sol::bases<UIButtonComponent>(),
			"SetPressedFunction", &UIScriptButton::SetPressedFunction,
			"GetPressedFunction", &UIScriptButton::GetPressedFunction,
			"SetReleasedFunction", &UIScriptButton::SetReleasedFunction,
			"GetReleasedFunction", &UIScriptButton::GetReleasedFunction,
			"SetClickedFunction", &UIScriptButton::SetClickedFunction,
			"GetClickedFunction", &UIScriptButton::GetClickedFunction
		);

		LuaClassDefinition classDef;
		classDef.name = "UIScriptButton";
		classDef.parent = "UIButtonComponent";
		classDef.functions = {
			{"SetPressedFunction", "void", {{"name", "string"}}},
			{"GetPressedFunction", "string", {}},
			{"SetReleasedFunction", "void", {{"name", "string"}}},
			{"GetReleasedFunction", "string", {}},
			{"SetClickedFunction", "void", {{"name", "string"}}},
			{"GetClickedFunction", "string", {}}
		};
		LuaBindings::PushLuaClassDefinition(classDef);
	}

	void RegisterText(sol::state_view p_luaState)
	{
		// UIText's position comes from its node's transform, so Lua sets it through the Node
		p_luaState.new_usertype<UIText>(
			"UIText",
			"SetText", [](UIText &p_text, const std::string &p_value)
			{
				p_text.SetText(p_value);
			},
			"GetText", &UIText::GetText,
			"SetColor", &UIText::SetColor,
			"GetColor", &UIText::GetColor,
			"SetEmSize", &UIText::SetEmSize,
			"GetEmSize", &UIText::GetEmSize,
			"SetAlignment", &UIText::SetAlignment,
			"GetHorizontalAlign", &UIText::GetHorizontalAlign,
			"GetVerticalAlign", &UIText::GetVerticalAlign
		);

		LuaClassDefinition classDef;
		classDef.name = "UIText";
		classDef.functions = {
			{"SetText", "void", {{"text", "string"}}},
			{"GetText", "string", {}},
			{"SetColor", "void", {{"color", "Vec4"}}},
			{"GetColor", "Vec4", {}},
			{"SetEmSize", "void", {{"emSize", "number"}}},
			{"GetEmSize", "number", {}},
			{"SetAlignment", "void", {{"horizontal", "HorizontalAlign"}, {"vertical", "VerticalAlign"}}},
			{"GetHorizontalAlign", "HorizontalAlign", {}},
			{"GetVerticalAlign", "VerticalAlign", {}}
		};
		LuaBindings::PushLuaClassDefinition(classDef);
	}
}

void Bindings::RegisterUI(sol::state_view p_luaState)
{
	RegisterAlignEnums(p_luaState);
	RegisterElement(p_luaState);
	RegisterCanvas(p_luaState);
	RegisterPanel(p_luaState);
	RegisterButton(p_luaState);
	RegisterScriptButton(p_luaState);
	RegisterText(p_luaState);
}
