
-- Called when script starts
function OnStart()
	print("TestingUICusorHovering script started");
end

-- Called every frame
function OnUpdate(dt)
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

-- Called to render variables in the script
function RenderUI()

end
