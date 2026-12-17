local suctionSystem = require("SuctionSystem")

function OnStart()
    tracy.ZoneBeginN("AddToFishSuctionSystem OnStart")

    suctionSystem.RegisterCollectible(self)

    tracy.ZoneEnd()
end

function OnUpdate(dt)
end

function OnDestroy()
    suctionSystem.UnregisterCollectible(self)
end
