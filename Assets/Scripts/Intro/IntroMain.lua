--[[ 
  This is the main script file for the boat intro.

  The player experiences this once at startup, then it transitions to the ordinary boat script after the first dive.

  ORDER OF EVENTS

  - Player spawns on deck
    - wait for input
]]


local MovementModifiers = require("MovementModifiers")
local Await = require("Utils.Await")
local GameFlags = require("GameFlags")

local INTRO_WALK_SPEED = 2.5

local intro = nil

-- Blocks player control and sets player position
local function IntroSequence()
    print("Intro started, awaiting first player input...")
    MovementModifiers.SetHasControl(false)

    -- Wait for player input
    Await.Until(MovementModifiers.GetReceivedFirstInput)
    print("Got first input, waiting...")

    -- TODO: black screen with text

    Await.Seconds(1.0)
    MovementModifiers.SetHasControl(true)

    -- Don't continue until intro is done
    Await.Until(GameFlags.IsIntroFinished)
    print("Intro finished")

    -- TODO: post intro stuff
end


-- ==========================================================
-- ScriptComponent funcs
-- ==========================================================
function OnStart()
    -- Module state survives scene reloads, so we reset it here
    GameFlags.ResetIntro()
    MovementModifiers.ResetFirstInput()
    MovementModifiers.SetHasControl(true)
    MovementModifiers.SetWalkSpeedOverride(INTRO_WALK_SPEED)

    print("Running intro")
    intro = Await.Start(IntroSequence, "Intro")
end

function OnUpdate(dt)
    MovementModifiers.SetWalkSpeedOverride(INTRO_WALK_SPEED)
    intro:Update(dt)
end

function RenderUI()
    ImGui.Text("Script what runs when game is gaming but only the first time")
end

function OnDestroy()
    -- Intro is unloaded when the pod leaves, give back control
    MovementModifiers.SetHasControl(true)
    MovementModifiers.ClearWalkSpeedOverride()
end