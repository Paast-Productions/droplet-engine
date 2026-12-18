local suctionSystem = require("SuctionSystem")

local registered = false

function OnStart()
end

function OnUpdate(dt)

    --HACK
    if not registered then
        suctionSystem.RegisterCollectible(self)
    end 
end

function OnDestroy()
    suctionSystem.UnregisterCollectible(self)
end
