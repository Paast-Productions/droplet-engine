#pragma once
#include "resource/IStaticResource.hpp"

#include <slang/slang-com-ptr.h>
#include <slang/slang.h>
#include <memory>

namespace Droplet
{
    /// @brief Class for shader resources.
    class ShaderResource : public IStaticResource
    {
    public:
        /// @brief What type of shader this is
        enum class ShaderType : uint8_t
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
	    
        ShaderResource(ShaderType p_type, Slang::ComPtr<slang::IBlob> p_shaderByteCode);

        /// @brief Creates a fallback instance of a shader resource (nullptr bytecode).
        /// @return The shader.
        static std::unique_ptr<ShaderResource> CreateFallback();
        
        /// @return The type of shader this shader resource represents.
        [[nodiscard]] ShaderType GetType() const;
        
        /// @return The byte code of the shader blob.
        [[nodiscard]] Slang::ComPtr<slang::IBlob> GetByteCode() const;

        /// @brief Releases held SPIR-V and frees the ram
        void ReleaseRam();

    private:
        Slang::ComPtr<slang::IBlob> m_byteCode = nullptr; ///< held SPIR-V
        ShaderType m_type = ShaderType::Vertex; ///< self-identifier
    };
}
