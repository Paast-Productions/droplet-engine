
-- Called when script starts
function OnStart()

end

-- Called every frame
function OnUpdate(dt)

end

function OnTrigger(dt, node)
    print("OnTriggerStay: " .. tostring(node:GetName()) .. " -> " .. tostring(self:GetName()))
end

function OnTriggerEnter(dt, node)
    print("OnTriggerEnter: " .. tostring(node:GetName()) .. " -> " .. tostring(self:GetName()))
end

function OnTriggerExit(dt, node)
    print("OnTriggerExit: " .. tostring(node:GetName()) .. " -> " .. tostring(self:GetName()))
end

function RenderUI()

end
