
local interactionRange = 1.0 -- 2 is quite far with 90 fov, adjust as needed
local interactionAngle = 5.0

local scene
local debugDrawEnabled = false

-- Interactables show a child node named InteractPrompt (e.g. a "Press E" text) while they are the target.
-- Kept as an ID: the prompt's node can be destroyed (e.g. picked up) between frames.
-- to enable prompts, interactables
local currentPromptId = nil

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
    local transform = self:GetTransform()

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
    local origin = self:GetTransform():GetPosition(TransformSpace.World)
    local directions = GetRayDirections()

    local bestTarget = nil
    local bestDistance = interactionRange

    for _, direction in ipairs(directions) do
        local ray = Ray.new(origin, direction)
        local targets = scene:RaycastNodes(ray)

        for _, target in ipairs(targets) do
            if target ~= nil then
                local interactable = target:GetInteractableComponent()

                if interactable ~= nil then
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

local function FindPrompt(target)
    for _, child in ipairs(target:GetChildren()) do
        if child:GetName() == "InteractPrompt" then
            return child
        end
    end

    return nil
end

local function UpdatePrompt(target)
    local prompt = nil

    if target ~= nil then
        prompt = FindPrompt(target)
    end

    local promptId = prompt and prompt:GetID() or nil

    if promptId == currentPromptId then
        return
    end

    if currentPromptId ~= nil then
        local oldPrompt = scene:FindNodeById(currentPromptId)

        if oldPrompt ~= nil then
            oldPrompt:SetActiveSelf(false)
        end
    end

    if prompt ~= nil then
        prompt:SetActiveSelf(true)
    end

    currentPromptId = promptId
end

function OnStart()
    scene = self:GetScene()
end

function OnUpdate(dt)
    -- Toggle debug drawing.
    if Input:KeyPressed(Key.B) then
        debugDrawEnabled = not debugDrawEnabled
        print("Interaction debug draw:", debugDrawEnabled)
    end

    local origin = self:GetTransform():GetPosition(TransformSpace.World)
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

    UpdatePrompt(target)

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
