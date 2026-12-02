local function onStart()
    print("UITest")
end

function OnStart()
    onStart()
end

function OnUpdate()
    local ui = self:GetUIComponent()

    -- local center01 = ui:WorldScreenForUI() -- returnerar t.ex. (0.5, 0.5) i 0.0..1.0-rymd

    -- local halfW = 0.125 -- motsvarar bredd 0.25 i 0.0..1.0
    -- local halfH = 0.125 -- motsvarar höjd 0.25 i 0.0..1.0

    -- local rectMin = Vec2.new(center01.x - halfW, center01.y - halfH)
    -- local rectMax = Vec2.new(center01.x + halfW, center01.y + halfH)

    local rectMin = Vec2.new(0.0, 0.0)
    local rectMax = Vec2.new(0.0, 0.0)

    local inside = ui:IsPointInsideRectangle(rectMin, rectMax)
end

function RenderUI()
end