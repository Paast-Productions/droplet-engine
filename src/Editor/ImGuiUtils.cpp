#ifdef _EDITOR
#include "Editor/ImGuiUtils.hpp"
#include <ImGui/imgui.h>
#include <ImGui/imgui_stdlib.h>
#include <ImGui/imgui_internal.h>

using namespace ImGui;


static void WrapMousePosEx(int axises_mask, const ImRect &wrap_rect)
{
	ImGuiContext &g = *GImGui;
	IM_ASSERT(axises_mask == 1 || axises_mask == 2 || axises_mask == (1 | 2));
	ImVec2 p_mouse = g.IO.MousePos;

	for (int axis = 0; axis < 2; axis++)
	{
		if ((axises_mask & (1 << axis)) == 0)
		{
			continue;
		}

		if (p_mouse[axis] >= wrap_rect.Max[axis])
		{
			p_mouse[axis] = wrap_rect.Min[axis] + 1.0f;
		}
		else if (p_mouse[axis] <= wrap_rect.Min[axis])
		{
			p_mouse[axis] = wrap_rect.Max[axis] - 1.0f;
		}
	}

	if (p_mouse.x != g.IO.MousePos.x || p_mouse.y != g.IO.MousePos.y)
	{
		ImGui::TeleportMousePos(p_mouse);
	}
}

static void WrapMousePos(int axises_mask)
{
	ImGuiContext &g = *GImGui;
#ifdef IMGUI_HAS_DOCK
	if (g.IO.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
	{
		const ImGuiPlatformMonitor *monitor = ImGui::GetViewportPlatformMonitor(g.MouseViewport);
		WrapMousePosEx(axises_mask, ImRect(monitor->MainPos, monitor->MainPos + monitor->MainSize - ImVec2(1.0f, 1.0f)));
	}
	else
#endif
	{
		ImGuiViewport *viewport = ImGui::GetMainViewport();
		WrapMousePosEx(axises_mask, ImRect(viewport->Pos, viewport->Pos + viewport->Size - ImVec2(1.0f, 1.0f)));
	}
}

void ImGui::LockToItem(bool p_hideMouse)
{
	static ImGuiID target_item = 0;
	static ImVec2  prev_mous_pos;

	ImGuiContext &g = *GImGui;
	ImGuiID id = GetItemID();

	if (IsItemActive() && (!GetInputTextState(id) || g.InputTextDeactivatedState.ID == id))
	{
		if (target_item == 0)
		{
			target_item = id;
			prev_mous_pos = GetMousePos();
		}

		WrapMousePos(1 << ImGuiAxis_X);

		if (p_hideMouse)
		{
			SetMouseCursor(ImGuiMouseCursor_None);
		}
	}
	else if (target_item > 0 && target_item == id && (IsItemDeactivated() || g.InputTextDeactivatedState.ID != id))
	{
		TeleportMousePos(prev_mous_pos);
		target_item = 0;
	}
}


void ImGui::SearchBar(std::string &p_outFilter, ImVec2 p_minMax, bool p_focusOnAppearing)
{
	if (p_minMax.y <= 0.0)
		p_minMax.y = std::numeric_limits<float>::max();
	if (p_minMax.y <= p_minMax.x) p_minMax.y = p_minMax.x + 1;

	ImVec2 currSize = ImGui::GetContentRegionMax();
	float padding = ImGui::GetStyle().WindowPadding.x;
	float popupWidth = std::clamp(currSize.x - padding, p_minMax.x, p_minMax.y);
	float inputBoxPosX = ImGui::GetCursorPosX();

	if (p_focusOnAppearing && ImGui::IsWindowAppearing())
		ImGui::SetKeyboardFocusHere(0);

	ImGui::SetNextItemWidth(popupWidth - padding);
	ImGui::InputText("##Filter", &p_outFilter, ImGuiInputTextFlags_AutoSelectAll);
	if (!ImGui::IsItemActive() && p_outFilter.empty())
	{
		ImGui::SameLine(inputBoxPosX + padding);
		ImGui::TextDisabled("Search");
	}

	if (!p_outFilter.empty())
		std::transform(p_outFilter.begin(), p_outFilter.end(), p_outFilter.begin(), ::tolower);
}

#endif
