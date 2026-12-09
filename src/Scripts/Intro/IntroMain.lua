--[[ 
  This is the main script file for the boat intro.

  The player experiences this once at startup, then it transitions to the ordinary boat script after the first dive.

  ORDER OF EVENTS

  - Player spawns in deck
    - wait for input
]]


local MovementModifiers = require("MovementModifiers")
local Await = require("Utils.Await")


-- Blocks player control and sets player position
local function StartScene()
    MovementModifiers.SetHasControl(false) -- block control
    print("Intro started...")

    Await.Until(MovementModifiers.GetReceivedFirstInput)
    print("Got first input, waiting...")

    Await.Seconds(2.0)
    print("Finished waiting!")


    MovementModifiers.SetHasControl(false)
    Await.Seconds(1.5)
    MovementModifiers.SetHasControl(true)

    print("Intro finished")
end


-- ==========================================================
-- ScriptComponent funcs
-- ==========================================================
function OnStart()
    StartScene()
end

function OnUpdate(dt)
end

function RenderUI()
    ImGui.Text("Script what runs when game is gaming but only the first time :\)")
end
