local GameFlags = require("GameFlags")

-- Called when script starts
function OnStart()
    print("hallo dar")
    if GameFlags.GetGameEnd() then
        for _, child in ipairs(self:GetChildren()) do
            if (child:GetName() == "fog") then
                child:SetActiveSelf(false)
            else
                child:SetActiveSelf(true)
            end
        end
    end
end

-- Called every frame
function OnUpdate(dt)

end

-- Called to render variables in the script
function RenderUI()

end
