local CurrentScene = {}

CurrentScene.CurrentScene = 1

function CurrentScene.GetCurrentScene()
    return CurrentScene.CurrentScene
end

function CurrentScene.SetCurrentScene(p_scene)
    CurrentScene.CurrentScene = p_scene
end

return CurrentScene