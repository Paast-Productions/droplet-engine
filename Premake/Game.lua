project "Game"
    kind "ConsoleApp"

    location(projectsPath)

    targetdir(targetBuildPath .. "/%{prj.name}")
    debugdir(targetBuildPath .. "/%{prj.name}")
    objdir(objBuildPath .. "/%{prj.name}")

    local vkPath = os.getenv("VULKAN_SDK")

    UseGamePCH()

    defines(TracyDefines())
    defines{ 
        "IMGUI_DISABLE",
        "_GAME",
        "GLM_ENABLE_EXPERIMENTAL",
	}

    if _OPTIONS["portable"] then
        defines{
            "ROOT_PATH=" .. AddQuotation(".")
        }
        
        local portablePath = rootPath .. "/PortableBuild"
        
        postbuildcommands{
            "{MKDIR} " .. AddQuotation(portablePath),
            "{COPYFILE} " .. AddQuotation(targetBuildPath .. "/%{prj.name}/Game.exe") .. " " .. AddQuotation(portablePath),
            "{COPYFILE} " .. AddQuotation(vkPath .. "/Bin/slang-compiler.dll") .. " " .. AddQuotation(portablePath),
            "{COPYDIR} " .. AddQuotation(rootPath .. "/Assets") .. " " .. AddQuotation(portablePath .. "/Assets"),
            "{COPYDIR} " .. AddQuotation(rootPath .. "/GameData") .. " " .. AddQuotation(portablePath .. "/GameData"),
            
            "{DELETE} " .. AddQuotation(portablePath .. "/Assets/Fonts/*.ttf"),
        }
    else
        defines{
            "ROOT_PATH=" .. AddQuotation(rootPath)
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
    
    if _OPTIONS["tracy"] ~= "off" then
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
		links { AddQuotation("slang-compiler"), AddQuotation("zlibstatic"), AddQuotation("assimp-mt"), AddQuotation("Jolt") }
    filter {}
    
    if _OPTIONS["portable"] then
        filter { "system:windows", "configurations:deploy" }
            kind "WindowedApp"
        filter {}
    end