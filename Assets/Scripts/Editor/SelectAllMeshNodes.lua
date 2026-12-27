local function collectMeshNodes(node, results)
    if node:GetMeshComponent() then
        table.insert(results, node)
    end

    for _, child in ipairs(node:GetChildren()) do
        collectMeshNodes(child, results)
    end
end

function OnRun()
    local meshNodes = {}
    for _, root in ipairs(Editor:GetRootNodes()) do
        collectMeshNodes(root, meshNodes)
    end

    Editor:ClearSelection()
    for _, node in ipairs(meshNodes) do
        Editor:SelectNode(node, true)
    end
end
