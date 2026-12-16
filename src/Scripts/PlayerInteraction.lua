local interactionRange = 2.0 -- 2 is quite far with 90 fov imo
local interactionAngle = 5.0

local scene
local debugDrawEnabled = false
local view -- rays are cast from the player's camera, measuring range from the player. If no valid camera is found it works like before

-- When interactables are in range to be interacted with they will show any of its children that are called 'Prompt'
local currentTargetId = nil  -- id of the interactable looked at, if any
local currentPromptsIds = {} -- children of target that have 'Prompt' in their names

local function Normalize(v)
    local length = math.sqrt(
        v.x * v.x +
        v.y * v.y +
        v.z * v.z
    )

    if length < 0.0001 then
        return v
    end

    return Vec3.new(
        v.x / length,
        v.y / length,
        v.z / length
    )
end

local function GetRayDirections()
    local transform = view:GetTransform()

    local forward = transform:GetForward(TransformSpace.World)
    local right = transform:GetRight(TransformSpace.World)
    local up = transform:GetUp(TransformSpace.World)

    local offset = math.tan(math.rad(interactionAngle))

    return {
        Normalize(forward),

        Normalize(Vec3.new(
            forward.x + right.x * offset,
            forward.y + right.y * offset,
            forward.z + right.z * offset
        )),

        Normalize(Vec3.new(
            forward.x - right.x * offset,
            forward.y - right.y * offset,
            forward.z - right.z * offset
        )),

        Normalize(Vec3.new(
            forward.x + up.x * offset,
            forward.y + up.y * offset,
            forward.z + up.z * offset
        )),

        Normalize(Vec3.new(
            forward.x - up.x * offset,
            forward.y - up.y * offset,
            forward.z - up.z * offset
        ))
    }
end

local function GetInteractionTarget()
    local rayOrigin = view:GetTransform():GetPosition(TransformSpace.World)
    local origin = self:GetTransform():GetPosition(TransformSpace.World)
    local directions = GetRayDirections()

    local bestTarget = nil
    local bestDistance = interactionRange

    for _, direction in ipairs(directions) do
        local ray = Ray.new(rayOrigin, direction)
        local targets = scene:RaycastNodes(ray)

        for _, target in ipairs(targets) do
            if target ~= nil then
                local interactable = target:GetInteractableComponent()

                if interactable ~= nil and interactable:IsActive() then
                    local position = target:GetTransform():GetPosition(TransformSpace.World)

                    local dx = position.x - origin.x
                    local dy = position.y - origin.y
                    local dz = position.z - origin.z

                    local distance = math.sqrt(
                        dx * dx +
                        dy * dy +
                        dz * dz
                    )

                    if distance <= bestDistance then
                        bestTarget = target
                        bestDistance = distance
                    end
                end
            end
        end
    end

    return bestTarget
end

local function UpdatePrompts(target)
    local targetId = target and target:GetID() or nil

    -- early out if target hasn't changed
    if targetId == currentTargetId then
        return
    end

    for _, id in ipairs(currentPromptsIds) do
        local oldPrompt = scene:FindNodeById(id)

        if oldPrompt ~= nil then
            oldPrompt:SetActiveSelf(false)
        end
    end

    currentTargetId = targetId
    currentPromptsIds = {}

    if target == nil then
        return
    end

    -- look for children with "Prompt" anywhere in their name
    for _, child in ipairs(target:GetChildren()) do
        if string.find(child:GetName(), "Prompt", 1, true) then
            child:SetActiveSelf(true)
            table.insert(currentPromptsIds, child:GetID())
        end
    end
end

-- Find the first node on the player named Camera that has a camera component and set that to view
local function FindCamera(node)
    for _, child in ipairs(node:GetChildren()) do
        if child:GetName() == "Camera" and child:GetCameraComponent() ~= nil then
            return child
        end

        local found = FindCamera(child)
        if found ~= nil then
            return found
        end
    end

    return nil
end

function OnStart()
    scene = self:GetScene()

    -- where to cast rays from
    view = FindCamera(self) or self
end

function OnUpdate(dt)
    -- Toggle debug drawing.
    if Input:KeyPressed(Key.B) then
        debugDrawEnabled = not debugDrawEnabled
        print("Interaction debug draw:", debugDrawEnabled)
    end

    local origin = view:GetTransform():GetPosition(TransformSpace.World)
    local directions = GetRayDirections()

    if debugDrawEnabled then
        for _, direction in ipairs(directions) do
            local ray = Ray.new(origin, direction)

            DebugDraw.DrawRay(
                ray,
                Vec4.new(1, 0, 0, 1),
                false
            )
        end
    end

    local target = GetInteractionTarget()

    UpdatePrompts(target)

    if not Input:KeyPressed(Key.E) then
        return
    end

    if target ~= nil then
        local interactable = target:GetInteractableComponent()

        if interactable ~= nil then
            interactable:Interact(self)
        end
    end
end

function RenderUI()
    _, interactionRange = ImGui.SliderFloat(
        "Interaction Range", interactionRange, 0.5, 100.0
    )

    _, interactionAngle = ImGui.SliderFloat(
        "Interaction Angle", interactionAngle, 1.0, 60.0
    )

    ImGui.Text("Debug Draw (B): " .. tostring(debugDrawEnabled))
end
