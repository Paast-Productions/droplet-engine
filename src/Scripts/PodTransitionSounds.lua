local PodSounds = require("PodSounds")

local PodComp = nil
local podAmbiance = nil

function OnStart()
    PodComp = self:GetParent():GetPodComponent()

    podAmbiance = self:GetAudioPlayer("pod-travel")

    PodSounds.SetIsTraveling(true)
end

function OnUpdate(dt)
    if PodComp == nil then
        print("PodComponent not found (PodTransition.lua)")
        return
    elseif podAmbiance == nil then
        print("podAmbiance not found (PodTransition.lua)")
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
end

function RenderUI()
end
