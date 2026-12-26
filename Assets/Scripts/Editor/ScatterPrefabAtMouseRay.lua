local prefabPath = "Fish.json"
local instanceCount = 8
local scatterRadius = 1.5

function RenderSettings()
    _, prefabPath = ImGui.InputText("Prefab path", prefabPath)
    _, instanceCount = ImGui.SliderInt("Instance count", instanceCount, 1, 32)
    _, scatterRadius = ImGui.SliderFloat("Scatter radius", scatterRadius, 0.1, 10.0)
    ImGui.Text("Scatter around the last ray hit in the Editor View.")
end

function OnRun()
    print("Scattering prefab " .. prefabPath .. " with " .. instanceCount .. " instances.")

    if prefabPath == "" then
        error("Enter a prefab path.")
    end

    local ray = Editor:GetMouseRay()
    if not ray then
        error("Hover the Editor View to capture a mouse ray before running this tool.")
    end

    local scene = Editor:GetActiveScene()
    if not scene then
        error("There is no active scene.")
    end

    local _, hit = scene:RaycastNode(ray)
    if not hit.didHit then
        error("The latest mouse ray did not hit a node.")
    end

    for _ = 1, instanceCount do
        local angle = math.random() * math.pi * 2
        local distance = math.sqrt(math.random()) * scatterRadius
        local position = Vec3.new(
            hit.point.x + math.cos(angle) * distance,
            hit.point.y,
            hit.point.z + math.sin(angle) * distance
        )
        Editor:LoadPrefab(prefabPath, position)
    end
end
