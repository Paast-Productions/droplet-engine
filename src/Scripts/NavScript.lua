local InteractableSystem = require("InteractableSystem")
local currentScene = require("CurrentScene")
local json = require("../Include/json")
local diveSite = currentScene.GetCurrentScene()
local Nav = nil

function OnStart()
    InteractableSystem.RegisterInteractable(self)
    diveSite = currentScene.GetCurrentScene()
    Nav = self:GetNavComponent()
    if Nav == nil then
        print("Nav component is unavailable!")
        return
    end
    SelectedScene()
end

function OnDestroy()
    InteractableSystem.UnregisterInteractable(self)
end

function SelectedScene()
     if diveSite == 1 then
        Nav:SetTargetSceneName("Divesite1")
    elseif diveSite == 2 then
        Nav:SetTargetSceneName("Divesite2")
    elseif diveSite == 3 then
        Nav:SetTargetSceneName("Divesite3")
    end
    local Children = self:GetChildren()
            for index, value in ipairs(Children) do
                print(value:GetName())
                if(value:GetName() == "0") then
                    if diveSite == 0 then
                        value:SetActiveSelf(true)
                    else
                        value:SetActiveSelf(false)
                    end
                end
                if(value:GetName() == "1") then
                    if diveSite == 1 then
                        value:SetActiveSelf(true)
                    else
                        value:SetActiveSelf(false)
                    end
                end
                if(value:GetName() == "2") then
                    if diveSite == 2 then
                        value:SetActiveSelf(true)
                    else
                        value:SetActiveSelf(false)
                    end
                end
                if(value:GetName() == "3") then
                    if diveSite == 3 then
                        value:SetActiveSelf(true)
                    else
                        value:SetActiveSelf(false)
                    end
                end
            end
    print("scene set:", Nav:GetTargetSceneName())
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

    print("here")
    if diveSite < 3 then
        diveSite = diveSite + 1
    else
        diveSite = 1
    end

    SelectedScene()
    currentScene.SetCurrentScene(diveSite)
    tracy.ZoneEnd()
end 

function RenderUI()
end

function Serialize()
    local data = {
        currentSite = diveSite
    }

    return json.encode(data)
end

function Deserialize(data)
    print("Deserialize raw:", type(data), data)
    if data == nil or data == "" then
        print("No saved data, defaulting to 0")
        diveSite = 0
        return
    end

    local ok, decoded = pcall(json.decode, data)
    if not ok or type(decoded) ~= "table" then
        print("Bad JSON:", decoded)
        diveSite = 0
        return
    end

    print("decoded.currentSite =", decoded.currentSite)
    diveSite = decoded.currentSite or 0
end