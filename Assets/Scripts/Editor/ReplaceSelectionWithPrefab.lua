local replacementPrefab = "Fish.json"

function RenderSettings()
    _, replacementPrefab = ImGui.InputText("Prefab path", replacementPrefab)
    ImGui.Text("Path is relative to GameData/Prefabs.")
end

function OnRun()
    if replacementPrefab == "" then
        error("Enter a prefab path.")
    end

    local selected = Editor:GetSelectedRootNodes()
    Editor:ClearSelection()

    for _, node in ipairs(selected) do
        local transform = node:GetTransform()
        local prefab = Editor:LoadPrefab(
            replacementPrefab,
            transform:GetPosition(TransformSpace.World)
        )
        prefab:GetTransform():SetRotation(
            transform:GetRotation(TransformSpace.World),
            TransformSpace.World
        )
        prefab:GetTransform():SetScale(transform:GetScale())

        Editor:RemoveNode(node)
        Editor:SelectNode(prefab, true)
    end
end
