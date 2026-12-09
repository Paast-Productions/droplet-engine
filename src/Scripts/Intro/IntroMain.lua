--[[ 
  This is the main script file for the boat intro.

  The player experiences this once at startup, then it transitions to the ordinary boat script after the first dive.

  ORDER OF EVENTS

  - Player spawns in deck
    - wait for input
]]


local MovementModifiers = require("MovementModifiers")
local Await = require("Utils.Await")

local intro = nil


-- Blocks player control and sets player position
local function IntroSequence()
    print("Intro started...")

    -- TODO: get player position, place them in the scene

    print("Awaiting first player input...")
    Await.Until(MovementModifiers.GetReceivedFirstInput)

    print("Got first input, waiting...")

    Await.Seconds(2.0)
    print("Finished waiting!")

    print("Intro finished")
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
