local uiComponent = nil
local size = Vec2.new(0.0,0.0)
local scale = Vec2.new(0.0,0.0)

local dirtyflag = false

function rebuildQuad()
    uiComponent:SetScale(scale)
    uiComponent:SetSize(size)

    dirtyflag = false
end


-- Called when script starts
function OnStart()
    uiComponent = self:GetUIElementComponent()

    if not uiComponent then
        print("not found ui component")
        return
    end

    size = uiComponent:GetSize()
    scale = uiComponent:GetScale()
end

-- Called every frame
function OnUpdate(dt)

    sizeMod = Vec2.new(0.1,0.0)
    cropMod = Vec2.new(0.15,0.0)


    if dirtyflag then 
        rebuildQuad()
    end

    if Input:KeyPressed(Key.Q) then
        size = GLM.V2Add(size,sizeMod)
        dirtyflag = true
    end

    if Input:KeyPressed(Key.E) then
        size = GLM.V2Sub(size,sizeMod)
        dirtyflag = true
    end

    if Input:KeyPressed(Key.A) then
        scale = GLM.V2Add(scale,cropMod)
        uiComponent:SetScale(scale)
        uiComponent:CropImage() 
    end

    if Input:KeyPressed(Key.D) then
        scale = GLM.V2Sub(scale,cropMod)
        uiComponent:SetScale(scale)
        uiComponent:CropImage() 
    end

end

-- Called to render variables in the script
function RenderUI()

end
