local randomizePosition = true
local randomizeRotation = true
local randomizeScale = true

local positionAxes = { x = true, y = true, z = true }
local rotationAxes = { x = true, y = true, z = true }
local scaleAxes = { x = true, y = true, z = true }

local positionMin = Vec3.new(-1.0, -1.0, -1.0)
local positionMax = Vec3.new(1.0, 1.0, 1.0)
local rotationMin = Vec3.new(-30.0, -30.0, -30.0)
local rotationMax = Vec3.new(30.0, 30.0, 30.0)
local scaleMin = Vec3.new(0.9, 0.9, 0.9)
local scaleMax = Vec3.new(1.1, 1.1, 1.1)

local relative = true
local spaceIndex = 1

local function randomBetween(minimum, maximum)
    if minimum > maximum then
        minimum, maximum = maximum, minimum
    end
    return minimum + math.random() * (maximum - minimum)
end

local function randomVector(axes, minimum, maximum, disabledValue)
    return Vec3.new(
        axes.x and randomBetween(minimum.x, maximum.x) or disabledValue,
        axes.y and randomBetween(minimum.y, maximum.y) or disabledValue,
        axes.z and randomBetween(minimum.z, maximum.z) or disabledValue
    )
end

local function vectorWithRandomAxes(current, axes, minimum, maximum, angleInDegrees)
    local result = randomVector(axes, minimum, maximum, 0.0)
    if angleInDegrees then
        result = Vec3.new(
            axes.x and math.rad(result.x) or current.x,
            axes.y and math.rad(result.y) or current.y,
            axes.z and math.rad(result.z) or current.z
        )
    else
        result = Vec3.new(
            axes.x and result.x or current.x,
            axes.y and result.y or current.y,
            axes.z and result.z or current.z
        )
    end
    return result
end

local function renderAxesAndRanges(label, axes, minimum, maximum, speed)
    ImGui.Text(label .. " axes")
    local changed
    changed, axes.x = ImGui.Checkbox("X##" .. label, axes.x)
    changed, axes.y = ImGui.Checkbox("Y##" .. label, axes.y)
    changed, axes.z = ImGui.Checkbox("Z##" .. label, axes.z)
    changed, minimum = ImGui.DragFloat3(label .. " minimum", minimum, speed)
    changed, maximum = ImGui.DragFloat3(label .. " maximum", maximum, speed)
    return minimum, maximum
end

function RenderSettings()
    ImGui.Text("Randomize all selected nodes.")
    local changed

    changed, randomizePosition = ImGui.Checkbox("Position", randomizePosition)
    if randomizePosition then
        positionMin, positionMax = renderAxesAndRanges(
            "Position",
            positionAxes,
            positionMin,
            positionMax,
            0.1
        )
    end

    changed, randomizeRotation = ImGui.Checkbox("Rotation", randomizeRotation)
    if randomizeRotation then
        rotationMin, rotationMax = renderAxesAndRanges(
            "Rotation (degrees)",
            rotationAxes,
            rotationMin,
            rotationMax,
            1.0
        )
    end

    changed, randomizeScale = ImGui.Checkbox("Scale", randomizeScale)
    if randomizeScale then
        scaleMin, scaleMax = renderAxesAndRanges("Scale", scaleAxes, scaleMin, scaleMax, 0.05)
    end

    changed, spaceIndex = ImGui.Combo("Position/rotation space", spaceIndex, { "Local", "World" })
    changed, relative = ImGui.Checkbox("Relative", relative)

    if relative then
        ImGui.Text("Position and rotation ranges are offsets; scale ranges are multipliers.")
    else
        ImGui.Text("Ranges set absolute values; disabled axes keep their current values.")
    end
    ImGui.Text("Scale is always local; the space setting applies to position and rotation.")
end

function OnRun()
    local selected = Editor:GetSelectedNodes()
    if #selected == 0 then
        error("Select at least one node.")
    end

    local space = spaceIndex == 2 and TransformSpace.World or TransformSpace.Local

    for _, node in ipairs(selected) do
        local transform = node:GetTransform()

        if randomizePosition then
            if relative then
                transform:Move(randomVector(positionAxes, positionMin, positionMax, 0.0), space)
            else
                local current = transform:GetPosition(space)
                transform:SetPosition(
                    vectorWithRandomAxes(current, positionAxes, positionMin, positionMax, false),
                    space
                )
            end
        end

        if randomizeRotation then
            if relative then
                local rotationOffset = randomVector(rotationAxes, rotationMin, rotationMax, 0.0)
                transform:RotateEuler(
                    Vec3.new(math.rad(rotationOffset.x), math.rad(rotationOffset.y), math.rad(rotationOffset.z)),
                    space
                )
            else
                local current = transform:GetEuler(space)
                transform:SetEuler(
                    vectorWithRandomAxes(current, rotationAxes, rotationMin, rotationMax, true),
                    space
                )
            end
        end

        if randomizeScale then
            local current = transform:GetScale()
            if relative then
                local factors = randomVector(scaleAxes, scaleMin, scaleMax, 1.0)
                transform:SetScale(Vec3.new(
                    current.x * factors.x,
                    current.y * factors.y,
                    current.z * factors.z
                ))
            else
                transform:SetScale(
                    vectorWithRandomAxes(current, scaleAxes, scaleMin, scaleMax, false)
                )
            end
        end
    end
end
