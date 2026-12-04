#ifdef _EDITOR
#include <Editor/ResourceSlot.hpp>

#include <ImGui/imgui.h>
#include <algorithm>
#include <cctype>
#include <string>
#include <unordered_map>
#include <Editor/DragDropFields.hpp>
#include <Editor/ImGuiUtils.hpp>
#include <Resource/GuidUtils.hpp>
#include <Resource/IStaticResource.hpp>
#include <Resource/Meta/MetaData.hpp>
#include <resource/ResourceManager.hpp>

namespace Droplet
{
    bool ResourceSlot(
        const char *p_label,
        GUID p_current,
        const std::string &p_currentDisplayName,
        GUID &p_outGUID,
        std::string &p_outDisplayName,
        Droplet::StaticResourceType p_expectedType,
        Droplet::ShaderResource::ShaderType p_expectedShader,
        std::span<const ResourceSlotChoice> p_choices)
    {
        using namespace ImGui;
        using namespace Droplet::Editor;

        bool changed = false;
        static std::unordered_map<ImGuiID, std::string> searchFilters;

        PushID(p_label);
        TableNextRow();
        TableNextColumn();
        AlignTextToFramePadding();
        TextUnformatted(p_label);
        TableNextColumn();

        const float clearW = GetFrameHeight();
        const float gap = GetStyle().ItemSpacing.x;

        const std::string text = p_current != Droplet::C_INVALID_GUID
            ? p_currentDisplayName
            : "None (drop resource here)";

        if (Button(text.c_str(), ImVec2(-(clearW + gap), 0.0f)))
        {
            OpenPopup("pick");
        }

        const ImGuiID popupID = GetID("pick");
        std::string &searchFilter = searchFilters[popupID];
        SetNextWindowSize(ImVec2(320.0f, 400.0f), ImGuiCond_Appearing);
        if (BeginPopup("pick"))
        {
            SearchBar(searchFilter, ImVec2(100.0f, 0.0f), true);

            std::string lowerSearch = searchFilter;
            std::transform(lowerSearch.begin(), lowerSearch.end(), lowerSearch.begin(),
                [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
            const auto matchesSearch = [&lowerSearch](const std::string &name)
            {
                std::string lowerName = name;
                std::transform(lowerName.begin(), lowerName.end(), lowerName.begin(),
                    [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
                return lowerName.find(lowerSearch) != std::string::npos;
            };

            std::vector<const MetaEntry *> resources =
                ResourceManager::GetInstance().GetRegisteredResources(p_expectedType);
            std::sort(resources.begin(), resources.end(), [](const MetaEntry *left, const MetaEntry *right)
            {
                if (left->displayName != right->displayName)
                {
                    return left->displayName < right->displayName;
                }
                return left->guid < right->guid;
            });
            const auto matchesSlot = [p_expectedType, p_expectedShader](const MetaEntry *entry)
            {
                return entry && entry->type == p_expectedType &&
                    (p_expectedType != StaticResourceType::Shader ||
                        entry->loadSettings.value(
                            MetaLoadSettings::C_SHADER_TYPE.key,
                            MetaLoadSettings::C_SHADER_TYPE.defaultValue) == p_expectedShader);
            };

            BeginChild("ResourceList", ImVec2(0.0f, 300.0f), true);
            bool hasVisibleChoice = false;
			PushID("choices");
            for (const ResourceSlotChoice &choice : p_choices)
            {
                if (!matchesSearch(choice.displayName))
                {
                    continue;
                }

				PushID(choice.guid);
                if (Selectable(choice.displayName.c_str(), choice.guid == p_current))
                {
                    p_outGUID = choice.guid;
                    p_outDisplayName = choice.displayName;
                    CloseCurrentPopup();
                    changed = true;
                }
                PopID();
                hasVisibleChoice = true;
            }
            PopID();

            PushID("entries");
            for (const MetaEntry *entry : resources)
            {
                if (!matchesSlot(entry) || !matchesSearch(entry->displayName))
                {
                    continue;
                }

                PushID(entry->guid);
                if (Selectable(entry->displayName.c_str(), entry->guid == p_current))
                {
                    p_outGUID = entry->guid;
                    p_outDisplayName = entry->displayName;
                    CloseCurrentPopup();
                    changed = true;
                }
                PopID();
                hasVisibleChoice = true;
            }
            PopID();

            if (!hasVisibleChoice)
            {
                TextDisabled(searchFilter.empty() ? "No accepted resources available" : "No matching resources");
            }
            EndChild();
            EndPopup();
        }

        if (BeginDragDropTarget())
        {
            if (const ImGuiPayload *pl =
                AcceptDragDropPayload(PAYLOAD_RESOURCE.data()))
            {
                if (pl->DataSize == sizeof(const Droplet::MetaEntry *))
                {
                    const auto *entryPtr =
                        *static_cast<const Droplet::MetaEntry *const *>(pl->Data);
                    Droplet::ShaderResource::ShaderType shaderType = entryPtr->loadSettings.value(Droplet::MetaLoadSettings::C_SHADER_TYPE.key, Droplet::MetaLoadSettings::C_SHADER_TYPE.defaultValue);
                    if (entryPtr->type == p_expectedType && shaderType == p_expectedShader)
                    {
                        // Access the complete entry.
                        p_outGUID = entryPtr->guid;
                        p_outDisplayName = entryPtr->displayName;
                        changed = true;
                    }
                }
            }
            if (const ImGuiPayload *pl =
                AcceptDragDropPayload(PAYLOAD_ASSET.data()))
            {
                if (pl->DataSize % sizeof(const Droplet::MetaEntry *) == 0)
                {
                    const auto *entries =
                        static_cast<const Droplet::MetaEntry *const *>(pl->Data);

                    const std::size_t count =
                        pl->DataSize / sizeof(const Droplet::MetaEntry *);

                    for (std::size_t i = 0; i < count; ++i)
                    {
                        const Droplet::MetaEntry *entry = entries[i];
                        Droplet::ShaderResource::ShaderType shaderType = entry->loadSettings.value(Droplet::MetaLoadSettings::C_SHADER_TYPE.key, Droplet::MetaLoadSettings::C_SHADER_TYPE.defaultValue);

                        if (entry && entry->type == p_expectedType && shaderType == p_expectedShader)
                        {
                            p_outGUID = entry->guid;
                            p_outDisplayName = entry->displayName;
                            changed = true;
                            break;
                        }
                    }
                }
            }

            EndDragDropTarget();
        }

        if (p_current != Droplet::C_INVALID_GUID && IsItemHovered())
        {
            SetTooltip(
                "GUID: %llu",
                static_cast<unsigned long long>(p_current));
        }

        SameLine();
        BeginDisabled(p_current == Droplet::C_INVALID_GUID);

        if (Button("X", ImVec2(clearW, clearW)))
        {
            p_outGUID = Droplet::C_INVALID_GUID;
            p_outDisplayName.clear();
            changed = true;
        }

        EndDisabled();

        PopID();
        return changed;
    }
}

#endif
