local menuScene = "MainMenu"

local previousButtonStates = {}
local pauseBehaviour = nil

local function ExitToMainMenu()
    SceneManagerInstance:LoadFromFile(menuScene)
    SceneManagerInstance:ActivateScene(menuScene)

    if SceneManagerInstance.CurrentScene ~= nil then
        local current = SceneManagerInstance:CurrentScene()

        if current then
            SceneManagerInstance:DeactivateScene(current)
        end
    end
end

-- Called when script starts
function OnStart()
    pauseBehaviour = self:GetPauseBehaviour()

    if pauseBehaviour ~= nil then
        pauseBehaviour:SetPaused(false)
    end
end

-- Called every frame
function OnUpdate(dt)
    if pauseBehaviour == nil then
        pauseBehaviour = self:GetPauseBehaviour()
    end

    if pauseBehaviour == nil or not pauseBehaviour:IsPaused() then
        return
    end

    for _, child in ipairs(self:GetChildren()) do
        if not child:IsActive() then
            goto continue
        end

        local buttonComp = child:GetUIButtonComponent()

        if buttonComp == nil then
            goto continue
        end

        local id = child:GetID()
        local isPressed = buttonComp:UpdateInteraction() == true
        local wasPressed = previousButtonStates[id] == true

        previousButtonStates[id] = isPressed

        if not isPressed or wasPressed then
            goto continue
        end

        local name = child:GetName()

        if name == "ResumeButton" then
            pauseBehaviour:SetPaused(false)
            return
        elseif name == "ExitButton" then
            ExitToMainMenu()
            return
        end

        ::continue::
    end
end

-- Called to render variables in the script
function RenderUI()

end