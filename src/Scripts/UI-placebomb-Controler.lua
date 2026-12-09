local ExplosiveButtonSystem = require("ExplosiveButtonSystem")

local explosiveUI = nil
-- Called when script starts
function OnStart()
    local children = self:GetChildren()
    if not children then
        print("GetChildren returned a nil value (UI-placebomb-Controler)")
        return
    end

    for _,child in ipairs(children) do
        if child:GetName() == "placebomb" then
            explosiveUI = child
        end
    end

    if not explosiveUI then
        print("Could not find child node placebomb in script: UI-placebomb-Controler")
        return
    end

end

-- Called every frame
function OnUpdate(dt)
    if ExplosiveButtonSystem.GetCanExplode() then
        explosiveUI:SetActiveSelf(true)
    else
        explosiveUI:SetActiveSelf(false)
    end
end

-- Called to render variables in the script
function RenderUI()

end
