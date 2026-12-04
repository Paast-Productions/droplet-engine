#include <resource/io/ShaderCompiler.hpp>

#include <Common/RenderData.hpp>

#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <iterator>
#include <print>
#include <stdexcept>
#include <string_view>
#include <utility>

using namespace Droplet;
using namespace Droplet::IO;

namespace
{
    Droplet::ShaderParameterType GetParameterType(std::string_view p_typeName)
    {
        if (p_typeName == "bool") return Droplet::ShaderParameterType::Bool;
        if (p_typeName == "int" || p_typeName == "int32_t") return Droplet::ShaderParameterType::Int;
        if (p_typeName == "uint" || p_typeName == "uint32_t") return Droplet::ShaderParameterType::UInt;
        if (p_typeName == "float") return Droplet::ShaderParameterType::Float;
        if (p_typeName == "float2") return Droplet::ShaderParameterType::Float2;
        if (p_typeName == "float3") return Droplet::ShaderParameterType::Float3;
        if (p_typeName == "float4") return Droplet::ShaderParameterType::Float4;

        return Droplet::ShaderParameterType::Float;
    }

    bool IsMaterialParameterType(std::string_view p_typeName)
    {
        return p_typeName == "bool" || p_typeName == "int" || p_typeName == "int32_t" ||
            p_typeName == "uint" || p_typeName == "uint32_t" || p_typeName == "float" ||
            p_typeName == "float2" || p_typeName == "float3" || p_typeName == "float4";
    }

    void ReflectGlobalParameters(
        slang::ProgramLayout *p_programLayout,
        Droplet::ShaderReflection &p_reflection)
    {
        slang::VariableLayoutReflection *globalParams = p_programLayout->getGlobalParamsVarLayout();
        if (!globalParams)
        {
            return;
        }

        slang::TypeLayoutReflection *globalType = globalParams->getTypeLayout();
        if (!globalType)
        {
            return;
        }

        for (unsigned int i = 0; i < globalType->getFieldCount(); ++i)
        {
            slang::VariableLayoutReflection *field = globalType->getFieldByIndex(i);
            if (!field || field->getCategory() != slang::ParameterCategory::Uniform)
            {
                continue;
            }

            slang::TypeLayoutReflection *fieldType = field->getTypeLayout();
            slang::TypeReflection *type = fieldType ? fieldType->getType() : nullptr;
            const char *typeName = fieldType ? fieldType->getName() : nullptr;
            if (!type || !typeName || !IsMaterialParameterType(typeName))
            {
                continue;
            }

            const char *name = field->getName();
            if (name && *name)
            {
                p_reflection.parameters.push_back({name, GetParameterType(typeName)});
            }
        }
    }

    void ReflectResources(
        slang::ProgramLayout *p_programLayout,
        Droplet::ShaderReflection &p_reflection)
    {
        slang::VariableLayoutReflection *globalParams = p_programLayout->getGlobalParamsVarLayout();
        slang::TypeLayoutReflection *globalType = globalParams ? globalParams->getTypeLayout() : nullptr;
        if (!globalType)
        {
            return;
        }

        for (unsigned int i = 0; i < globalType->getFieldCount(); ++i)
        {
            slang::VariableLayoutReflection *field = globalType->getFieldByIndex(i);
            slang::TypeLayoutReflection *fieldType = field ? field->getTypeLayout() : nullptr;
            slang::TypeReflection *type = fieldType ? fieldType->getType() : nullptr;
            if (!type)
            {
                continue;
            }

            const bool isArray = type->getKind() == slang::TypeReflection::Kind::Array;
            if (isArray)
            {
                fieldType = fieldType->getElementTypeLayout();
                type = fieldType ? fieldType->getType() : nullptr;
            }
            if (!type || type->getKind() != slang::TypeReflection::Kind::Resource)
            {
                continue;
            }

            Droplet::ShaderResourceKind kind;
            switch (type->getResourceShape() & SLANG_RESOURCE_BASE_SHAPE_MASK)
            {
            case SLANG_TEXTURE_2D:
                kind = Droplet::ShaderResourceKind::Texture2D;
                break;
            default:
                continue;
            }

            const char *name = field->getName();
            if (!name || !*name)
            {
                continue;
            }

            const SlangUInt set = field->getBindingSpace();
            const SlangUInt binding = field->getBindingIndex();
            p_reflection.resources.push_back({
                name,
                kind,
                set == SLANG_UNKNOWN_SIZE ? 0u : static_cast<std::uint32_t>(set),
                binding == SLANG_UNKNOWN_SIZE ? 0u : static_cast<std::uint32_t>(binding),
                isArray
            });
        }
    }

    void ReflectIndexBindings(
        slang::ProgramLayout *p_programLayout,
        Droplet::ShaderReflection &p_reflection)
    {
        constexpr std::string_view TEXTURE_PREFIX = "texture_";
        constexpr std::string_view BUFFER_PREFIX = "buffer_";

        for (unsigned int parameterIndex = 0; parameterIndex < p_programLayout->getParameterCount(); ++parameterIndex)
        {
            slang::VariableLayoutReflection *parameter = p_programLayout->getParameterByIndex(parameterIndex);
            if (!parameter || parameter->getCategory() != slang::ParameterCategory::PushConstantBuffer)
            {
                continue;
            }

            slang::TypeLayoutReflection *blockType = parameter->getTypeLayout();
            if (blockType && blockType->getType() &&
                blockType->getType()->getKind() == slang::TypeReflection::Kind::ConstantBuffer)
            {
                blockType = blockType->getElementTypeLayout();
            }
            if (!blockType || !blockType->getType() ||
                blockType->getType()->getKind() != slang::TypeReflection::Kind::Struct)
            {
                continue;
            }

            for (unsigned int fieldIndex = 0; fieldIndex < blockType->getFieldCount(); ++fieldIndex)
            {
                slang::VariableLayoutReflection *field = blockType->getFieldByIndex(fieldIndex);
                const char *rawName = field ? field->getName() : nullptr;
                if (!rawName || !*rawName)
                {
                    continue;
                }

                const std::string_view fieldName(rawName);
                Droplet::ShaderIndexKind kind;
                std::string_view name;
                if (fieldName.starts_with(TEXTURE_PREFIX))
                {
                    kind = ShaderIndexKind::Texture;
                    name = fieldName.substr(TEXTURE_PREFIX.size());
                }
                else if (fieldName.starts_with(BUFFER_PREFIX))
                {
                    kind = ShaderIndexKind::Buffer;
                    name = fieldName.substr(BUFFER_PREFIX.size());
                }
                else
                {
                    continue;
                }

                slang::TypeLayoutReflection *fieldType = field->getTypeLayout();
                slang::TypeReflection *type = fieldType ? fieldType->getType() : nullptr;
                if (!type || type->getKind() != slang::TypeReflection::Kind::Scalar ||
                    type->getScalarType() != slang::TypeReflection::ScalarType::UInt32)
                {
                    throw std::runtime_error(
                        "Material push-constant fields prefixed with texture_ or buffer_ must be uint32.");
                }
                if (name.empty())
                {
                    throw std::runtime_error("Material push-constant binding names cannot be empty.");
                }

                const std::size_t offset = field->getOffset(slang::ParameterCategory::PushConstantBuffer);
                if (offset == SLANG_UNKNOWN_SIZE || offset % sizeof(std::uint32_t) != 0 ||
                    offset + sizeof(std::uint32_t) > sizeof(Droplet::Common::PushConstantData))
                {
                    throw std::runtime_error("Material push-constant index is outside the 128-byte push-constant block.");
                }

                const auto duplicate = std::ranges::find_if(
                    p_reflection.indexBindings,
                    [name, kind](const Droplet::ShaderIndexBinding &binding)
                    {
                        return binding.kind == kind && binding.name == name;
                    });
                if (duplicate != p_reflection.indexBindings.end())
                {
                    throw std::runtime_error("Duplicate material push-constant binding name.");
                }

                const auto bindingCount = std::ranges::count(
                    p_reflection.indexBindings, kind, &Droplet::ShaderIndexBinding::kind);
                if (bindingCount >= 16)
                {
                    throw std::runtime_error("A shader may declare at most 16 texture and 16 buffer index fields.");
                }

                p_reflection.indexBindings.push_back({
                    std::string(name),
                    kind,
                    static_cast<std::uint32_t>(offset)
                });
            }
        }
    }

}

ShaderCompiler::ShaderCompiler()
{
    SlangResult res = slang::createGlobalSession(m_globalSession.writeRef());
    if (SLANG_FAILED(res))
    {
        throw std::runtime_error("Failed to initialize Slang Global Session.");
    }
}

ShaderCompilation ShaderCompiler::CompileShader(const std::filesystem::path &p_path) const
{
    
    Slang::ComPtr<slang::ISession> localSession {};
    
    slang::TargetDesc targetDesc
    {
        .format = SLANG_SPIRV,
        .profile = m_globalSession->findProfile("spirv_1_4")
    };
    
    std::array<slang::CompilerOptionEntry, 1> options
    {
        {
            {
                slang::CompilerOptionName::EmitSpirvDirectly,
                {slang::CompilerOptionValueKind::Int, 1, 0, nullptr, nullptr}
            }
        }
    };
    
    // Tell slang which directory to search in
    std::string searchDirectory = p_path.parent_path().generic_string();
    const char* searchPaths[] = { searchDirectory.c_str() };
    
    slang::SessionDesc sessionDesc 
    {  
        .targets = &targetDesc,
        .targetCount = 1,
        .defaultMatrixLayoutMode = SLANG_MATRIX_LAYOUT_COLUMN_MAJOR,
        .searchPaths = searchPaths,
        .searchPathCount = 1,
        .compilerOptionEntries = options.data(),
        .compilerOptionEntryCount = static_cast<std::uint32_t>(options.size()) 
    };
    
    m_globalSession->createSession(sessionDesc, localSession.writeRef());
    
    Slang::ComPtr<slang::IModule> module {};
    
    {
        Slang::ComPtr<slang::IBlob> errorBlob {};
        std::string moduleName = p_path.stem().string();
        module = localSession->loadModule(moduleName.c_str(), errorBlob.writeRef());
        
        if (!module)
        {
            // TODO: (LOGGING) Use logger for this
            if (errorBlob)
            {
                std::print("Shaderc Log:\n{0}", static_cast<const char*>(errorBlob->getBufferPointer()));
            }
            
            throw std::runtime_error("Failed to create slang module");
        }
    }
    
    std::array<slang::IComponentType*, 1> moduleComponent
    {
        {module}
    };
    
    Slang::ComPtr<slang::IComponentType> composedProgram {};
    
    {
        Slang::ComPtr<slang::IBlob> errorBlob {};
        SlangResult result
        {
            localSession->createCompositeComponentType
            (
                moduleComponent.data(),
                moduleComponent.size(),
                composedProgram.writeRef(),
                errorBlob.writeRef()
            )
        };
        
        if (result == SLANG_FAIL)
        {
            // TODO: (LOGGING) Use logger for this
            if (errorBlob)
            {
                std::print("Shaderc log:\n{0}", static_cast<const char*>(errorBlob->getBufferPointer()));
            }
            throw std::runtime_error("Failed to compose shader program");
        }
    }
    
    Slang::ComPtr<slang::IComponentType> linkedProgram {};
    
    {
        Slang::ComPtr<slang::IBlob> errorBlob {};
        SlangResult result 
        {  
            composedProgram->link
            (
                linkedProgram.writeRef(),
                errorBlob.writeRef()
            )
        };
        
        if (result == SLANG_FAIL)
        {
            // TODO: (LOGGING) Use logger for this
            if (errorBlob)
            {
                std::print("Shaderc log:\n{0}", static_cast<const char*>(errorBlob->getBufferPointer()));
            }
            throw std::runtime_error("Failed to link shader program");
        }
    }
    
    Slang::ComPtr<slang::IBlob> spirvCode {};
    
    {
        Slang::ComPtr<slang::IBlob> errorBlob {};
        SlangResult result
        {
            linkedProgram->getTargetCode
            (
                0,
                spirvCode.writeRef(),
                errorBlob.writeRef()
            )
        };
        
        if (result == SLANG_FAIL)
        {
            // TODO: (LOGGING) Use logger for this
            if (errorBlob)
            {
                std::print("Shaderc log:\n{0}", static_cast<const char*>(errorBlob->getBufferPointer()));
            }
            throw std::runtime_error("Failed to compile shader to SPIR-V");
        }
    }
    
    Slang::ComPtr<ISlangBlob> reflectionDiagnostics {};
    slang::ProgramLayout *programLayout = linkedProgram->getLayout(0, reflectionDiagnostics.writeRef());
    if (!programLayout)
    {
        throw std::runtime_error("Failed to reflect shader interface.");
    }

    ShaderCompilation compilation;
    compilation.byteCode = spirvCode;
    ReflectGlobalParameters(programLayout, compilation.reflection);
    ReflectResources(programLayout, compilation.reflection);
    ReflectIndexBindings(programLayout, compilation.reflection);
    return compilation;
}

std::vector<std::uint32_t> ShaderCompiler::CompileSpirv(
    const char *p_moduleName, const std::filesystem::path &p_sourcePath, const char *p_entryPointName) const
{
    return CompileSpirvWithReflection(p_moduleName, p_sourcePath, p_entryPointName).byteCode;
}

SpirvCompilation ShaderCompiler::CompileSpirvWithReflection(
    const char *p_moduleName, const std::filesystem::path &p_sourcePath, const char *p_entryPointName) const
{
    if (!p_moduleName || !p_entryPointName)
    {
        throw std::invalid_argument("CompileSpirv: no module or entry point name");
    }

    std::ifstream file(p_sourcePath, std::ios::binary);
    if (!file)
    {
        throw std::runtime_error("Failed to open file:" + p_sourcePath.string());
    }
    const std::string source{ std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
    const std::string path = p_sourcePath.string();

    slang::ISession &session = SpirvSession();

    Slang::ComPtr<ISlangBlob> moduleDiagnostics {};
    Slang::ComPtr<slang::IModule> module {
        session.loadModuleFromSourceString(p_moduleName, path.c_str(), source.c_str(), moduleDiagnostics.writeRef())
    };
    if (!module)
    {
        CheckSlangResult(SLANG_FAIL, ("Failed to load Slang module '" + std::string(p_moduleName) + "'").c_str(),
                         moduleDiagnostics.get());
    }

    Slang::ComPtr<slang::IEntryPoint> entryPoint {};
    CheckSlangResult(module->findEntryPointByName(p_entryPointName, entryPoint.writeRef()),
                     "Failed to find shader entry point");
    if (!entryPoint)
    {
        throw std::runtime_error("Slang entry point not found: " + std::string(p_entryPointName));
    }

    // the module with its one entry point, linked
    const std::array<slang::IComponentType *, 2> components { module.get(), entryPoint.get() };
    Slang::ComPtr<slang::IComponentType> program {};
    Slang::ComPtr<ISlangBlob> composeDiagnostics {};
    CheckSlangResult(session.createCompositeComponentType(components.data(), static_cast<SlangInt>(components.size()),
                                                          program.writeRef(), composeDiagnostics.writeRef()),
                     "Failed to compose Slang program", composeDiagnostics.get());

    Slang::ComPtr<slang::IComponentType> linkedProgram {};
    Slang::ComPtr<ISlangBlob> linkDiagnostics {};
    CheckSlangResult(program->link(linkedProgram.writeRef(), linkDiagnostics.writeRef()),
                     "Failed to link Slang program", linkDiagnostics.get());

    Slang::ComPtr<ISlangBlob> spirv {};
    Slang::ComPtr<ISlangBlob> compileDiagnostics {};
    CheckSlangResult(linkedProgram->getEntryPointCode(0, 0, spirv.writeRef(), compileDiagnostics.writeRef()),
                     "Failed to compile Slang entry point", compileDiagnostics.get());

    const std::size_t codeSize = spirv ? spirv->getBufferSize() : 0;
    if (codeSize == 0 || codeSize % sizeof(std::uint32_t) != 0)
    {
        throw std::runtime_error("Slang produced no or malformed SPIR-V");
    }
    SpirvCompilation compilation;
    compilation.byteCode.resize(codeSize / sizeof(std::uint32_t));
    std::memcpy(compilation.byteCode.data(), spirv->getBufferPointer(), codeSize);

    Slang::ComPtr<ISlangBlob> reflectionDiagnostics {};
    slang::ProgramLayout *programLayout = linkedProgram->getLayout(0, reflectionDiagnostics.writeRef());
    if (!programLayout)
    {
        throw std::runtime_error("Failed to reflect shader interface.");
    }
    ReflectGlobalParameters(programLayout, compilation.reflection);
    ReflectResources(programLayout, compilation.reflection);
    ReflectIndexBindings(programLayout, compilation.reflection);
    return compilation;
}

slang::ISession &ShaderCompiler::SpirvSession() const
{
    if (m_spirvSession)
    {
        return *m_spirvSession;
    }

    const slang::TargetDesc target
    {
        .format = SLANG_SPIRV,
        .profile = m_globalSession->findProfile("spirv_1_4")
    };

    // entry points keep their names (vMain, fMain, cMain...) instead of becoming "main"
    std::array<slang::CompilerOptionEntry, 2> options {};
    options[0].name = slang::CompilerOptionName::EmitSpirvDirectly;
    options[0].value.kind = slang::CompilerOptionValueKind::Int;
    options[0].value.intValue0 = 1;
    options[1].name = slang::CompilerOptionName::VulkanUseEntryPointName;
    options[1].value.kind = slang::CompilerOptionValueKind::Int;
    options[1].value.intValue0 = 1;

    const slang::SessionDesc sessionDesc
    {
        .targets = &target,
        .targetCount = 1,
        .defaultMatrixLayoutMode = SLANG_MATRIX_LAYOUT_COLUMN_MAJOR,
        .compilerOptionEntries = options.data(),
        .compilerOptionEntryCount = static_cast<std::uint32_t>(options.size())
    };
    CheckSlangResult(m_globalSession->createSession(sessionDesc, m_spirvSession.writeRef()),
                     "Failed to create Slang session");
    return *m_spirvSession;
}

void ShaderCompiler::CheckSlangResult(SlangResult p_result, const char *p_message, ISlangBlob *p_diagnostics)
{
    if (SLANG_SUCCEEDED(p_result))
    {
        return;
    }

    std::string error { p_message };
    if (p_diagnostics && p_diagnostics->getBufferPointer())
    {
        std::string details(static_cast<const char *>(p_diagnostics->getBufferPointer()), p_diagnostics->getBufferSize());
        while (!details.empty() && details.back() == '\0')
        {
            details.pop_back();
        }
        if (!details.empty())
        {
            error += ": " + details;
        }
    }
    throw std::runtime_error(error);
}
