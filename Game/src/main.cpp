#include <Engine/Engine.hpp>
#include <SceneSystem/Scene.hpp>
#include <cstdio>
#include <ScriptSystem/ScriptSystem.hpp>
#include <tracy/public/tracy/Tracy.hpp>
#include <GameInput.hpp>
#include <chrono>

namespace
{
    struct SceneConfig
    {
        const char * path{nullptr};
        const char * name{nullptr};
    };

    struct GameConfig
    {
        static constexpr int C_WIDTH = 1280; 
        static constexpr int C_HEIGHT = 720;

        Droplet::EngineConfig engineConfig{
            .WindowConfig = {
                .title = "D.R.O.N.E.",
                .width =  C_WIDTH,
                .height = C_HEIGHT
            },
            .UpdateFlags = Droplet::UpdateFlags::EditorFlags
        };
        const char * scriptsPath = ROOT_PATH "/Assets/Scripts";
        SceneConfig startScene = {
            .path = ROOT_PATH "/GameData/Scenes/BoatScene.json",
            .name = "BoatScene"
        };

        const Droplet::UpdateFlags updateFlags = Droplet::UpdateFlags::GameFlags;
    } g_Config{};
}

int main([[maybe_unused]] int argc, [[maybe_unused]] char **argv)
{
    // TODO: (DEBUG) Check if Tracy is enabled and if so, sleep for a few seconds to allow the profiler to connect before starting the engine
    ZoneScopedN("Game"); // NOTE: Scoped Tracy calls should almost always be on the first line of their scope

    Droplet::Engine engine(g_Config.engineConfig);

    SDL_Window *wnd = engine.GetWindow();
    if (!wnd)
    {
        return 1;
    }

    bool run = true;

    // Set the script path for where the engine will look for scripts
    Droplet::Script::ScriptSystem::Get().SetScriptPath(g_Config.scriptsPath);

    auto boatScene = engine.GetSceneManager().LoadFromFile(g_Config.startScene.path);

	int timeAccumulator = 0;
    while (!boatScene.lock()->AreResourcesLoaded())
    {
        timeAccumulator++;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));

        if (timeAccumulator > 1000)
        {
			break; // Timeout after 1 second to prevent infinite loop if resources fail to load
        }
    }

    engine.GetSceneManager().ActivateScene(g_Config.startScene.name);

    //Do one update without game flags set to prevent physics components landing at (0,0,0)
    switch (engine.Update())
    {
    case Droplet::DROPLET_RETURNTYPE::OK:
        break;

    case Droplet::DROPLET_RETURNTYPE::EXIT:
        run = false;
        break;

    default:
    case Droplet::DROPLET_RETURNTYPE::EXIT_ERROR:
        run = false;
        break;
    }

    Droplet::EngineFlagsOwner::SetUpdateFlags(g_Config.updateFlags);
    
    bool fullscreen = true;

    // game gets control of the cursor
    Droplet::GameInput::Get().SetGameCursorControl(true);
    Droplet::GameInput::Get().SetGameCursorLocked(true);
    
    SDL_SetWindowFullscreen(wnd, fullscreen);
    

    FrameMark;

    // Run main loop
    while (run)
    {
        ZoneScopedN("Main Loop"); // NOTE: Scoped Tracy calls should almost always be on the first line of their scope

        switch (engine.Update())
        {
        case Droplet::DROPLET_RETURNTYPE::OK:
            break;
        
        case Droplet::DROPLET_RETURNTYPE::EXIT:
            run = false;
            break;

        default:
        case Droplet::DROPLET_RETURNTYPE::EXIT_ERROR:
            run = false;
            break;
        }

        switch (engine.Render())
        {
        case Droplet::DROPLET_RETURNTYPE::OK:
            break;
        
        case Droplet::DROPLET_RETURNTYPE::EXIT:
            run = false;
            break;

        default:
        case Droplet::DROPLET_RETURNTYPE::EXIT_ERROR:
            run = false;
            break;
        }

        if (Droplet::GameInput::Get().KeyHeld(Droplet::Key::KeyLCTRL) && 
            Droplet::GameInput::Get().KeyHeld(Droplet::Key::KeyLALT) && 
            Droplet::GameInput::Get().KeyPressed(Droplet::Key::KeyEnter))
        {
            fullscreen = !fullscreen;
            SDL_SetWindowFullscreen(wnd, fullscreen);
        }
    }

    return 0;
}
