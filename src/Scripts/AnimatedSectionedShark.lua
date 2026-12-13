
local sections = nil

-- Called when script starts
function OnStart()
end

-- Called every frame
function OnUpdate(dt)
    if sections == nil then
        sections = {}

        local children = self:GetChildren(true)
        local i = 1
        for _, child in ipairs(children) do
            sections[i] = child
            i = i + 1
        end
    end

    -- TODO: Sway each section like a top-down swimming shark
end

-- Called to render variables in the script
function RenderUI()
    for _, section in ipairs(sections) do
        ImGui.Text("Section " .. section:GetName())
    end
end
