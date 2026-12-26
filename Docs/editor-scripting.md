@page editor-scripting Editor Scripting

Editor scripts live in the `Editor` folder in the Scripts Browser. Choose **Add Editor Script**
to create a script template, then use **Run in Editor** from the script's context menu or
**Run Selected** in the toolbar.

Every editor script defines `OnRun()`, which performs the tool's work. An optional
`RenderSettings()` function is called in a modal before the script runs. The modal blocks the
script until **Apply** is pressed; **Cancel** closes it without calling `OnRun()`. If
`RenderSettings()` is omitted, `OnRun()` runs immediately.

```lua
local replacementPrefab = "Fish.json"

function RenderSettings()
    ImGui.Text("Replace the selected nodes with the fish prefab.")
end

function OnRun()
    local selected = Editor:GetSelectedRootNodes()
    Editor:ClearSelection()

    for _, node in ipairs(selected) do
        local transform = node:GetTransform()
        local prefab = Editor:LoadPrefab(replacementPrefab, transform:GetPosition(TransformSpace.World))
        prefab:GetTransform():SetRotation(transform:GetRotation(TransformSpace.World), TransformSpace.World)
        prefab:GetTransform():SetScale(transform:GetScale())
        Editor:RemoveNode(node)
        Editor:SelectNode(prefab, true)
    end
end
```

The `Editor` binding provides the active scene, root and selected nodes, selection operations,
and the latest mouse ray over the Editor View (`GetMouseRay()` returns `nil` until the view has
been hovered). `CreateNode`, `LoadPrefab`, `AddChild`, and `RemoveNode` record structural
changes for undo. Call `Editor:RecordNodeBeforeChange(node)` before changing the values of an
unselected node so those changes can also be undone. Prefab paths passed to `LoadPrefab()` are
relative to `GameData/Prefabs`.

Example tools are available in `Assets/Scripts/Editor`:

- `SelectAllMeshNodes.lua` selects every node with a mesh component and runs immediately.
- `ReplaceSelectionWithPrefab.lua` replaces the selected root nodes with a configurable prefab.
- `ScatterPrefabAtMouseRay.lua` places a configurable number of prefabs around the latest scene-view ray hit.

The scatter example uses the last ray captured while the pointer was over the Editor View. Hover the
desired surface before running the script; the settings modal can then be used without losing that
ray.
