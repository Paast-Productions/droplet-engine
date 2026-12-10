--[[ 
  This is the main script file for the boat intro.

  The player experiences this once at startup, then it transitions to the ordinary boat script after the first dive.

  ORDER OF EVENTS

  - Player spawns in deck
    - wait for input
]]


local PodDoor = require("PodDoor")
local MovementModifiers = require("MovementModifiers")
local Await = require("Utils.Await")
local GameFlags = require("GameFlags")

local intro = nil

-- Blocks player control and sets player position
local function IntroSequence()
    print("Intro started, awaiting first player input...")
    MovementModifiers.SetHasControl(false)

    -- Wait for player input
    Await.Until(MovementModifiers.GetReceivedFirstInput)
    print("Got first input, waiting...")

    Await.Seconds(3.0)
    MovementModifiers.SetHasControl(true)

    -- Don't continue until intro is done
    -- Flag gets set when breaker switch is interacted with
    Await.Until(GameFlags.IsIntroFinished == true)
    print("Intro finished")

    -- TODO: post intro stuff
end


-- ==========================================================
-- ScriptComponent funcs
-- ==========================================================
function OnStart()
    -- Module state survives scene reloads, so reset it here
    MovementModifiers.ResetFirstInput()
    MovementModifiers.SetHasControl(true)

    print("Running intro")
    intro = Await.Start(IntroSequence, "Intro")
end

function OnUpdate(dt)
    intro:Update(dt)
end

function RenderUI()
    ImGui.Text("Script what runs when game is gaming but only the first time")
end
