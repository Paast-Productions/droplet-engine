![Icon](Docs/img/engine-icon.ico)

# Droplet Engine

**Droplet** is a C++23 game engine built by PAAST22h at Blekinge Institute of Technology. It was created for D.R.O.N.E. and ships with an in-engine Editor for building scenes, plus a separate Game application that runs them.

![Editor](Docs/img/EditorPreview.png)

![Particles](Docs/img/Particles.gif)


## Features

- **Vulkan renderer** with a low-level abstraction layer.
- **Scene system** built on node hierarchies with components, prefabs, and game-wide behaviours.
- **Resource manager** with tracked asynchronous loading and editor hot reload.
- **Physics** through Jolt, including mesh colliders and collision layers.
- **Audio** powered by [Dalia](https://github.com/amHumminG/dalia).
- **Lua scripting** via sol2, including editor hot-reloading.
- **Editor** with hierarchy and inspector windows, a scene view, a resource browser, and undo/redo.
- **Debugging and profiling** through Tracy, ImGui, and debug line drawing.
- **Shader pipeline** using Slang, compiled to SPIR-V.


## Repository layout

| Path | Contents |
| ---- | -------- |
| `include/`, `src/` | Engine source, split into subsystems (Core, Math, Graphics, Resource, SceneSystem, ScriptSystem, Audio, Engine, and others). |
| `Editor/` | Editor application source, layouts, styles, and resources. |
| `Game/` | Game application source and game-specific C++ code. |
| `Assets/` | Shaders, meshes, textures, fonts, audio, materials, and scripts. |
| `GameData/` | Scenes, prefabs, behaviours, audio hierarchy, and collision and draw layer definitions. |
| `Premake/` | Build scripts for the engine, editor, game, and external libraries. |
| `External/` | Third-party libraries, including Assimp, Jolt, SDL, GLM, Gli, Sol2, LuaJIT, ImGui, Tracy, and GoogleTest. |

## Getting started

### Prerequisites

- A Windows operating system (Linux support W.I.P)
- A C++23 compiler (MSVC on Windows, GCC or Clang on Linux).
- [Premake 5](https://premake.github.io/), used to generate project files.
- The [Vulkan SDK](https://vulkan.lunarg.com/), with `VULKAN_SDK` set on Windows.
- [Doxygen](https://www.doxygen.nl/), optional, for building the API documentation.

### Build

Generate project files from the repository root. Use the action for your platform, for example `vs2022` on Windows or `gmake` on Linux:

```sh
premake5 vs2022        # or: premake5 gmake
```

Project files are written to `Generated/`, and build output goes to `Build/`. Add `--game` to build the Game application instead of the Editor:

```sh
premake5 vs2022 --game
```

Open the generated solution (or run `make` in `Generated/` on Linux) and build the `debug`, `release`, or `deploy` configuration.

Before the first launch, run the **SlugGenerator** project to create the `.slug` font files used for text rendering. See [`Devtools/SlugGenerator/README.md`](Devtools/SlugGenerator/README.md).

### Clean

```sh
premake5 clean         # remove Generated/, Build/, and doxygen/html
premake5 clean -h      # list the finer-grained options
```

### Documentation

Generate the API documentation with Doxygen:

```sh
premake5 doxygen
```

Open the generated site in `doxygen/html`. The landing page is sourced from [`Docs/index.md`](Docs/index.md), and additional guides are listed in [`Docs/guides.md`](Docs/guides.md).

## Project structure

The engine is organised in layers. Game code sits on top of the engine, and the engine sits on top of the platform layer and external libraries.

- **Core:** shared types, math, memory, assertions, and file IO.
- **Resource:** the resource manager and loaders for textures, meshes, shaders & audio.
- **Graphics:** SDL windowing and the Vulkan abstraction.
- **SceneSystem:** scenes, nodes, components, and the serialization.
- **ScriptSystem:** Lua loading and bindings.
- **Editor:** the Editor UI, built on ImGui.
- **Game:** engine setup required to launch games built with Droplet.

## Contributing

Contributions are welcome. Keep changes focused, follow the existing code style, and make sure the Editor and Game both build in `debug`, `release`, and Game builds in `deploy` before opening a pull request.

## License

Droplet Engine is released under the [MIT License](LICENSE). Third-party libraries in `External/` and `Devtools/SlugGenerator/` keep their own licenses. See their included license files and `Devtools/SlugGenerator/THIRD_PARTY_NOTICES.md`.
