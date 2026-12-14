
local suctionSystem = require("SuctionSystem")
local registered = false

-- Called when script starts
function OnStart()
end

-- Called every frame
function OnUpdate(dt)
    if not registered then
        suctionSystem.RegisterCollectible(self)
        registered = true
    end
end

-- Called to render variables in the script
function RenderUI()

end

function OnDestroy()
    suctionSystem.UnRegisterCollectible(self)
end
