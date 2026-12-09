local PodSounds = require("PodSounds")

local PodComp = nil
local podAmbiance = nil

function OnStart()
    tracy.ZoneBeginN("PodTransitionSounds OnStart")

    PodComp = self:GetParent():GetPodComponent()

    podAmbiance = self:GetAudioPlayer("pod-travel")

    PodSounds.SetIsTraveling(true)
    tracy.ZoneEnd()
end

function OnUpdate(dt)
    tracy.ZoneBeginN("PodTransitionSounds OnUpdate")
    if PodComp == nil then
        print("PodComponent not found (PodTransition.lua)")
        tracy.ZoneEnd()
        return
    elseif podAmbiance == nil then
        print("podAmbiance not found (PodTransition.lua)")
        tracy.ZoneEnd()
        return
    end

    -- Pitch changes depending on direction
    if PodSounds:GetIsTraveling() then
        if PodComp:GetTargetSceneName() == "BoatScene" then
            podAmbiance:SetPitch(1)
        else
            podAmbiance:SetPitch(0.5)
        end

        if not podAmbiance:IsPlaying() then
            podAmbiance:Play()
        end
    end

    tracy.ZoneEnd()
end

function RenderUI()
end
