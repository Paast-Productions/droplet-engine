local pauseBehaviour = nil
local pauseMenuNode = nil

local function GoBack()
    pauseMenuNode:SetActiveSelf(true)
    pauseBehaviour:EnablePausing(true)
    self:SetActiveSelf(false)
end

-- Called when script starts
function OnStart()
    pauseBehaviour = self:GetPauseBehaviour()
    pauseMenuNode = self:GetParent():GetChildByName("Buttons")
end

-- Called every frame
function OnUpdate(dt)
    if pauseBehaviour == nil then
        print("pauseBehaviour was nil, trying again...")
        pauseBehaviour = self:GetPauseBehaviour()
        return -- In case we just can't find the behaviour, we won't spam errors.
    end

    for _, child in ipairs(self:GetChildren(true)) do
        local buttonComp = child:GetUIButtonComponent()
        if buttonComp == nil then
            goto continue
        end

        if buttonComp:UpdateInteraction() then
            local name = child:GetName()
            if name == "BackButton" then
                if pauseMenuNode then
                    GoBack()
                else
                    pauseMenuNode = self:GetParent():GetChildByName("Buttons")
                end
            end
        end
        ::continue::
    end

    if Input:KeyPressed(Key.Escape) then
        GoBack()
    end
end

-- Called to render variables in the script
function RenderUI()

end
