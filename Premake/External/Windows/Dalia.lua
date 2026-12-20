project "Dalia"
    location(projectsPath)

    local moduleDirectory = AddQuotation(externalPath .. "/%{prj.name}")
    local tracyIncludeDir = AddQuotation(targetBuildPath .. "/External/include/tracy/public")
    local objDirectory = AddQuotation(objBuildPath .. "/%{prj.name}")
    local installDirectory = AddQuotation(targetBuildPath .. "/External")

    targetdir(targetBuildPath .. "/External")
    objdir(objBuildPath .. "/%{prj.name}")

    kind "Utility"
    dependson { "tracy" }
	
	local tracyState = _OPTIONS["tracy"] or "on"
	local daliaProfile = tracyState == "on" and not _OPTIONS["game"] and "ON" or "OFF"

    local tracyOnDemand = "on"
    local tracyFibers = "on"
    
	if _OPTIONS["tracy-features"] ~= nil then
        tracyOnDemand = "off"
        tracyFibers = "off"
		if _OPTIONS["tracy-features"] ~= "none" then
			for name in string.gmatch(_OPTIONS["tracy-features"], "[^,%s]+") do
                if name == "on-demand" then
                    tracyOnDemand = "on"
                elseif name == "fibers" then
                    tracyFibers = "on"
                end
			end
		end
	end

    -- convert to capitalized form for CMake
    tracyState = tracyState:upper()
    tracyOnDemand = tracyOnDemand:upper()
    tracyFibers = tracyFibers:upper()

    local cmakeCommonFlags =
    " -DCMAKE_INSTALL_PREFIX=" .. installDirectory ..
    " -DDALIA_BUILD_STUDIO=OFF" ..
    " -DDALIA_BUILD_SANDBOX=OFF" ..
    " -DDALIA_BUILD_TESTS=OFF" ..
    " -DTRACY_ENABLE=" .. tracyState ..
    " -DTRACY_ON_DEMAND=" .. tracyOnDemand ..
    " -DTRACY_FIBERS=" .. tracyFibers ..
    " -DDALIA_PROFILE_ENABLE=" .. daliaProfile

    if tracyState == "ON" then
        cmakeCommonFlags = cmakeCommonFlags ..
        " -DDALIA_TRACY_INCLUDE_DIR=" .. tracyIncludeDir
    end

    filter "configurations:release or deploy"
        prebuildcommands{
            "{MKDIR} " .. objDirectory,
            "cmake -S " .. moduleDirectory .. " -B " .. objDirectory .. " -DCMAKE_MSVC_RUNTIME_LIBRARY='MultiThreaded'" .. cmakeCommonFlags,
            "cmake --build " .. objDirectory .. " --config Release --target install",
        }
    filter "configurations:debug"
        prebuildcommands{
            "{MKDIR} " .. objDirectory,
            "cmake -S " .. moduleDirectory .. " -B " .. objDirectory .. " -DCMAKE_MSVC_RUNTIME_LIBRARY='MultiThreadedDebug'" .. cmakeCommonFlags,
            "cmake --build " .. objDirectory .. " --config Debug --target install",
        }
    filter {}
