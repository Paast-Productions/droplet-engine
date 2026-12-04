#pragma once
#include "resource/IStaticResource.hpp"

#include <slang/slang-com-ptr.h>
#include <slang/slang.h>
#include <memory>
#include "resource/types/ShaderReflection.hpp"

namespace Droplet
{
    /// @brief Class for shader resources.
    class ShaderResource : public IStaticResource
    {
    public:
        enum class ShaderType
        {
            Vertex,
            Fragment,
            Geometry,
            Compute,
            TessellationControl,
            TessellationEvaluation,
            Mesh,
            Task,
        };
	    
        ShaderResource(
            ShaderType p_type,
            Slang::ComPtr<slang::IBlob> p_shaderByteCode,
            ShaderReflection p_reflection = {});

        /// @brief Creates a fallback instance of a shader resource (nullptr bytecode).
        /// @return The shader.
        static std::unique_ptr<ShaderResource> CreateFallback();
        
        /// @return The type of shader this shader resource represents.
        [[nodiscard]] ShaderType GetType() const;
        
        /// @return The byte code of the shader blob.
        [[nodiscard]] Slang::ComPtr<slang::IBlob> GetByteCode() const;

        /// @return The resource and parameter reflection produced when this shader was compiled.
        [[nodiscard]] const ShaderReflection &GetReflection() const { return m_reflection; }

        /// @brief Releases the pointer to the byte code stored in RAM.
        void ReleaseRam();

    private:
        ShaderType m_type = ShaderType::Vertex;
        Slang::ComPtr<slang::IBlob> m_byteCode = nullptr;
        ShaderReflection m_reflection;
    };
}
