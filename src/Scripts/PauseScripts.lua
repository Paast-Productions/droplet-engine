
-- Called when script starts
function OnStart()

end

-- Called every frame
function OnUpdate(dt)
    for _, child in ipairs(self:GetChildren()) do
        local buttonComp = child:GetUIButtonComponent()
        if buttonComp == nil then
            goto continue
        end

        local isPressed = buttonComp:UpdateInteraction()
        if isPressed == nil then
            goto continue
        end

        if isPressed then
            local name = child:GetName()
            if name == "ResumeButton" then
                print("Resume")
            elseif name == "ExitButton" then
                print("Exit")
            end
        end
        ::continue::
    end

end

-- Called to render variables in the script
function RenderUI()

end
