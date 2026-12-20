project "Engine"
    kind "StaticLib"

    location(projectsPath)

    defines(TracyDefines())
    defines{
        "GLM_ENABLE_EXPERIMENTAL",
		"IMGUI_DEFINE_MATH_OPERATORS",
        "VULKAN_HPP_NO_CONSTRUCTORS",
    }

    if _OPTIONS["portable"] then
        defines{
            "ROOT_PATH=" .. AddQuotation(".")
        }
    else
        defines{
            -- Should this be relative?
            "ROOT_PATH=" .. AddQuotation("../../../..")
        }
    end

    if not _OPTIONS["game"] then
        defines{
            "TRACY_ENABLE", 
            "TRACY_ON_DEMAND",
            "TRACY_FIBERS",
            "TRACY_MEMORY"
        }
    end

    targetdir(targetBuildPath .. "/%{prj.name}")
    objdir(objBuildPath .. "/%{prj.name}")

    UseGraphicsPCH()

    if _TARGET_OS == "windows" then

        buildoptions {"/Zi", "/bigobj"}
        
        -- vkPath required as windows doesn't add the vulkan sdk to lib path'
        local vkPath = os.getenv("VULKAN_SDK")

        includedirs
        {
            "../include",
            "../include/**",
            vkPath .. "/Include",
            targetBuildPath .. "/External/include/",
        }

    else

        includedirs
        {
            "../include",
            "../include/**",
            targetBuildPath .. "/External/include"
        }

    end

    dependson
    {
        --"GoogleTest",
        "ImGui",
        "IconFontCppHeaders",
        "Sol2",
        "json",
        "tracy",
        "VulkanMemoryAllocator",
        "SPIRV-Cross",
        "Jolt",
        "Assimp",
        "SDL",
        "GLM",
        "Stb",
        "Gli",
        "bvh",
        "Dalia",
        "ole32",
        "avrt"
    }
    --buildoptions { "-FIEnginePCH.hpp" }

    files {
        "../include/**.hpp",
        "../include/**.inl",
        "../src/**.cpp",
    }
    
    removefiles {
        "../src/Debug/TracyTrackedAlloc.cpp"
    }

    --pchheader "%{prj.location}/EnginePCH.hpp"
    --pchsource "%{prj.location}/EnginePCH.cpp"
