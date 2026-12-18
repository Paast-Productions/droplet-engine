local pauseBehaviour = nil
local keybindListNode = nil

-- Called when script starts
function OnStart()
    pauseBehaviour = self:GetPauseBehaviour()
    keybindListNode = self:GetParent():GetChildByName("KeybindsList")
    pauseBehaviour:EnablePausing(true)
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

            if name == "ResumeButton" then
                pauseBehaviour:SetPaused(false)
            elseif name == "KeybindsButton" then
                if keybindListNode then
		            keybindListNode:SetActiveSelf(true)
                    pauseBehaviour:EnablePausing(false)
                    self:SetActiveSelf(false)
                else
                    keybindListNode = self:GetParent():GetChildByName("KeybindsList")
                end

            elseif name == "QuitButton" then
                local uiQuitComp = self:GetUIQuitComponent()
                if uiQuitComp then
                    uiQuitComp:Quit()
                end
            end
        end

        ::continue::
    end

end

-- Called to render variables in the script
function RenderUI()

end
