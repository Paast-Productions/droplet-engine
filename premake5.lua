require "Premake/Utilities/Clean"
require "Premake/Utilities/Helper"
require "Premake/Utilities/Doxygen"
require "Premake/Utilities/GameOption"
require "Premake/Utilities/Tracy"

workspace "DropletEngine"
    
    location "Generated"
    cppdialect "C++23"
    multiprocessorcompile "On"

    if _OPTIONS["game"] then
        startproject "Game"
    else
        startproject "Editor"
    end
    
    warnings "Extra"
    externalanglebrackets "On"
    externalwarnings "Off"
    --fatalwarnings { "All" }
    multiprocessorcompile "On"
    configurations { "debug", "release", "deploy" }

    architecture "x86_64"
    staticruntime "on"

    filter "configurations:debug"
        runtime "Debug"
        defines { "DEBUG", "JPH_DEBUG" }
        symbols "On"
        optimize "Off"
    filter "configurations:release"
        runtime "Release"
        defines { "NDEBUG" }
        symbols "On"
        optimize "On"
    filter "configurations:deploy"
        runtime "Release"
        defines { "NDEBUG", "DEPLOY" }
		optimize "Full"
        linktimeoptimization "On"
		symbols "Off"
    filter {}

    if _OPTIONS["game"] then
        defines { "_GAME", "IMGUI_DISABLE" }
    else
        defines { "_EDITOR" }
    end

    filter "system:linux"
        buildoptions { "-fopenmp", "-pipe" }
        linkoptions { "-fopenmp" }
    filter "system:windows"
        buildoptions { "/openmp" }
    filter { "system:windows", "configurations:debug" }
        linkoptions { "/DEBUG:FASTLINK" }
    filter {}

-- [[ PATHS ]] --

rootPath = path.getdirectory(_SCRIPT)
targetBuildPath = path.getdirectory(_SCRIPT) .. "/Build/Target/%{cfg.buildcfg}"
objBuildPath = path.getdirectory(_SCRIPT) .. "/Build/Obj/%{cfg.buildcfg}"
includePath = path.getdirectory(_SCRIPT) .. "/include"
srcPath = path.getdirectory(_SCRIPT) .. "/src"
externalPath = path.getdirectory(_SCRIPT) .. "/External"
projectsPath = path.getdirectory(_SCRIPT) .. "/Generated"

-- [[ SOURCE ]] --

if _OPTIONS["game"] then
    include "Premake/Game"
else
    include "Premake/Editor"
end

include "Premake/Test"
include "Premake/Engine"

-- [[ SAMPLES ]] --
-- IF NEW SAMPLES ARE TO BE ADDED, INCLUDE THEIR PREMAKE LUA HERE, and undo the comment on --group "Samples"
-- File path starts from Premake/
-- Source files should be in Samples/[sample name]

group "Samples"


group ""

group "Devtools"

include "Premake/Devtools/SlugGenerator"

group ""

-- [[ EXTERNAL ]] --

group "External"

include "Premake/External/ImGui"
include "Premake/External/Droplet-ImGuizmo"
include "Premake/External/json"
include "Premake/External/tracy"
include "Premake/External/Stb"
include "Premake/External/IconFontCppHeaders"
include "Premake/External/PortableFileDialogs"
include "Premake/External/VulkanMemoryAllocator"
include "Premake/External/SPIRV-Cross"
include "Premake/External/bvh"
include "Premake/External/Gli"
include "Premake/External/Sol2"
include "Premake/External/LuaJIT"
--include "Premake/External/Lua"

if _TARGET_OS == 'windows' then
    include "Premake/External/Windows/GoogleTest"
    include "Premake/External/Windows/Assimp"
    include "Premake/External/Windows/Dalia"
    include "Premake/External/Windows/Jolt"
    include "Premake/External/Windows/GLM"
    include "Premake/External/Windows/SDL"
end

if _TARGET_OS == 'linux' then
    include "Premake/External/Linux/GoogleTest"
    include "Premake/External/Linux/Assimp"
    include "Premake/External/Linux/Jolt"
end

group ""
