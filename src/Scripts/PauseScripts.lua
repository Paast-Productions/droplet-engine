local menuScene = "MainMenu"
local previousButtonStates = {}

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

        local name = child:GetName()
        local wasPressed = previousButtonStates[name] or false
        previousButtonStates[name] = isPressed

        if isPressed and not wasPressed then
            if name == "ResumeButton" then
                print("Resume")
            elseif name == "ExitButton" then
                SceneManagerInstance:LoadFromFile(menuScene)
                SceneManagerInstance:ActivateScene(menuScene)
                
                if SceneManagerInstance.CurrentScene ~= nil then
                    local current = SceneManagerInstance:CurrentScene()
                    if current then
                        SceneManagerInstance:DeactivateScene(current)
                    end
                end
            end
        end
        ::continue::
    end

end

-- Called to render variables in the script
function RenderUI()

end
