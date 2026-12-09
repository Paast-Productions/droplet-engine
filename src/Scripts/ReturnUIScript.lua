local PodButtonSystem = require("PodButtonSystem")

local ReturnUI = nil
-- Called when script starts
function OnStart()
    local children = self:GetChildren()
    if not children then
        print("GetChildren returned nil value (ReturnUI)")
        return
    end
    for _,child in ipairs(children) do
        if child:GetName() == "ReturnUI" then
            ReturnUI = child
        end
    end
end

-- Called every frame
function OnUpdate(dt)
    if PodButtonSystem.GetCanEnterPod() == true then
        print("true")
        ReturnUI:SetActiveSelf(true)
    else
        print("false")
        ReturnUI:SetActiveSelf(false)
    end
end

-- Called to render variables in the script
function RenderUI()

end
