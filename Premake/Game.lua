project "Game"
    kind "ConsoleApp"

    location(projectsPath)

    targetdir(targetBuildPath .. "/%{prj.name}")
    debugdir(targetBuildPath .. "/%{prj.name}")
    objdir(objBuildPath .. "/%{prj.name}")

    local vkPath = os.getenv("VULKAN_SDK")

    UseGamePCH()

    defines{ 
        "IMGUI_DISABLE",
        "_GAME",
		"TRACY_ENABLE", 
		"TRACY_ON_DEMAND",
		"TRACY_FIBERS",
		"TRACY_MEMORY",
        "GLM_ENABLE_EXPERIMENTAL",
        "ROOT_PATH=" .. AddQuotation(rootPath)
	}

    if _TARGET_OS == "windows" then

        buildoptions {"/Zi"}

        entrypoint "mainCRTStartup"
        
        includedirs
        {
            "../include",
            "../include/**",
            "../Game/include",
            "../Game/include/**",
            vkPath .. "/Include",
            targetBuildPath .. "/External/include/"
        }

        libdirs
        {
            targetBuildPath .. "/External/lib",
            targetBuildPath .. "/External/lib64",
            targetBuildPath .. "/Engine",
            vkPath .. "/Lib"
        }

        files 
        { 
            "../Game/resources.rc", 
            "../Game/drone-icon.ico" 
        }

    else

        includedirs
        {
            "../include",
            "../include/**",
            "../Game/include",
            "../Game/include/**",
            targetBuildPath .. "/External/include/"
        }

        libdirs
        {
            targetBuildPath .. "/External/lib",
            targetBuildPath .. "/External/lib64",
            targetBuildPath .. "/Engine"
        }

    end

    dependson 
    {
        "Engine",
        "json",
        "tracy",
        "LuaJIT",
        "Jolt",
        "Dalia"
    }

    files
    {
        "../Game/include/**.hpp",
        "../Game/src/**.cpp"
    }
    
    if not _OPTIONS["game"] then
        files
        {
            "../src/Debug/TracyTrackedAlloc.cpp"
        }
    end


links 
    {
        "Engine",
        "VulkanMemoryAllocator",
        "SPIRV-Cross",
        "tracy",
        "dalia_engine",
        "ole32",
        "avrt",
        "setupapi",
        "version",
        "winmm",
        "Imm32",
        AddQuotation("glm"),
        AddQuotation("SDL3-static"),
        AddQuotation("vulkan-1"),
		AddQuotation("lua51")
    }

    filter "configurations:debug"
		links { AddQuotation("Slangd"), AddQuotation("zlibstaticd"), AddQuotation("assimp-mtd"), AddQuotation("Joltd") }
    filter "configurations:release or deploy"
		links { AddQuotation("Slang"), AddQuotation("zlibstatic"), AddQuotation("assimp-mt"), AddQuotation("Jolt") }
    filter {}