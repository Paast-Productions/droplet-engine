local function onStart()
    print("UITest")
end

function OnStart()
    onStart()
end

function OnUpdate()
    local transform = self:GetTransform()
    local ui = self:GetUIComponent()
    if transform == nil or ui == nil then
        return
    end

    -- local worldPos = transform:GetPosition()
    -- local scale = transform:GetScale()

    -- local rect = ui:GetGameViewRect()
    -- local centerX = (rect.x + rect.z) * 0.5
    -- local centerY = (rect.y + rect.w) * 0.5

    -- if Input:KeyHeld(Key.W) then 
    --     print("CenterX ->" .. centerX .. " , " .. " CenterY-> " .. centerY);
    -- end 


    -- local halfW = math.abs(scale.x * 100) * 0.5
    -- local halfH = math.abs(scale.y * 100) * 0.5

    -- local rectMin = Vec2.new(centerX - halfW, centerY - halfH)
    -- local rectMax = Vec2.new(centerX + halfW, centerY + halfH)

    -- local inside = ui:IsPointInsideRectangle(rectMin, rectMax)

    -- local inside = ui:IsPointInsideRectangle(rectMin, rectMax)

    local center01 = ui:WorldScreenForUI() -- returnerar t.ex. (0.5, 0.5) i 0.0..1.0-rymd

    local halfW = 0.125 -- motsvarar bredd 0.25 i 0.0..1.0
    local halfH = 0.125 -- motsvarar höjd 0.25 i 0.0..1.0

    local rectMin = Vec2.new(center01.x - halfW, center01.y - halfH)
    local rectMax = Vec2.new(center01.x + halfW, center01.y + halfH)

    local inside = ui:IsPointInsideRectangle(rectMin, rectMax)
    
end

function RenderUI()
end