local InteractableSystem = require("InteractableSystem")


function OnStart()
    InteractableSystem.RegisterInteractable(self)
end

function OnDestroy()
    InteractableSystem.UnregisterInteractable(self)
end

function OnTrigger(dt, node)
    tracy.ZoneBeginN("BoatEngine OnTrigger")

    local player = node:GetPlayerComponent()

    if player == nil then
        tracy.ZoneEnd()
        return
    end

    local pb = player:GetPlayerBehaviour()

    if pb == nil then
        tracy.ZoneEnd()
        return
    end

    local Nav = self:GetNavComponent()
    if Nav == nil then
        print("Nav component is unavailable!")
        tracy.ZoneEnd()
        return
    end
    print("here")
    Nav:SetTargetSceneName("Internlevel")
    print("scene set:", Nav:GetTargetSceneName())
    tracy.ZoneEnd()
end 

function RenderUI()
end