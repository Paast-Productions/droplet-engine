-- SPIRV-Cross's core (reading SPIR-V), built here so it uses the workspace's static runtime: the Vulkan SDK's
-- libraries use the DLL one and cannot be linked with it
project "SPIRV-Cross"
    kind "StaticLib"
    language "C++"
    location(projectsPath)

    warnings "Off"

    targetdir(targetBuildPath .. "/External/lib")
    objdir(objBuildPath .. "/%{prj.name}")

    local sourcePath = rootPath .. "/External/SPIRV-Cross"

    files
    {
        sourcePath .. "/spirv_cross.cpp",
        sourcePath .. "/spirv_parser.cpp",
        sourcePath .. "/spirv_cross_parsed_ir.cpp",
        sourcePath .. "/spirv_cfg.cpp",
    }

    -- the headers the engine includes as <spirv_cross/...>
    local spirvCrossPath = targetBuildPath .. "/External/include/spirv_cross"

    prebuildcommands
    {
        "{MKDIR} " .. AddQuotation(spirvCrossPath),
        "{COPYFILE} " .. AddQuotation(sourcePath .. "/spirv_cross.hpp") .. " " .. AddQuotation(spirvCrossPath),
        "{COPYFILE} " .. AddQuotation(sourcePath .. "/spirv.hpp") .. " " .. AddQuotation(spirvCrossPath),
        "{COPYFILE} " .. AddQuotation(sourcePath .. "/spirv_cfg.hpp") .. " " .. AddQuotation(spirvCrossPath),
        "{COPYFILE} " .. AddQuotation(sourcePath .. "/spirv_common.hpp") .. " " .. AddQuotation(spirvCrossPath),
        "{COPYFILE} " .. AddQuotation(sourcePath .. "/spirv_cross_parsed_ir.hpp") .. " " .. AddQuotation(spirvCrossPath),
        "{COPYFILE} " .. AddQuotation(sourcePath .. "/spirv_cross_containers.hpp") .. " " .. AddQuotation(spirvCrossPath),
        "{COPYFILE} " .. AddQuotation(sourcePath .. "/spirv_cross_error_handling.hpp") .. " " .. AddQuotation(spirvCrossPath)
    }
