local pb = nil
local parent = nil
local level = nil
local freeze1 = nil
local freeze2 = nil
local freeze3 = nil
local freeze4 = nil
local freeze5 = nil

-- Called when script starts
function OnStart()
    local children = self:GetChildren()
    if not children then
        print("GetChildren returned nil value (ReturnUI)")
        return
    end
    for _,child in ipairs(children) do
        if child:GetName() == "Freeze1" then
            freeze1 = child
        end
        if child:GetName() == "Freeze2" then
            freeze2 = child
        end
        if child:GetName() == "Freeze3" then
            freeze3 = child
        end
        if child:GetName() == "Freeze4" then
            freeze4 = child
        end
        if child:GetName() == "Freeze5" then
            freeze5 = child
        end
    end
end

-- Called every frame
function OnUpdate(dt)
    pb = self:GetPlayerBehaviour()

    if pb == nil then
        print("pb is niL!=!==!")
        return
    end
    local freezeLevel = pb:GetFreezeLevel() / 200

    if freezeLevel >= 1 and freezeLevel < 2 then
        freeze1:SetActiveSelf(true)
    else
        freeze1:SetActiveSelf(false)
    end

    if freezeLevel >= 2 and freezeLevel < 3 then
        freeze2:SetActiveSelf(true)
    else
        freeze2:SetActiveSelf(false)
    end

    if freezeLevel >= 3 and freezeLevel < 4 then
        freeze3:SetActiveSelf(true)
    else
        freeze3:SetActiveSelf(false)
    end

    if freezeLevel >= 4 and freezeLevel < 5 then
        freeze4:SetActiveSelf(true)
    else
        freeze4:SetActiveSelf(false)
    end

    if freezeLevel >= 5 and freezeLevel < 6 then
        freeze5:SetActiveSelf(true)
    else
        freeze5:SetActiveSelf(false)
    end
end

-- Called to render variables in the script
function RenderUI()

end
