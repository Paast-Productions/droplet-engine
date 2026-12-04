#include "ShaderResource.hpp"

#include <tracy/public/tracy/Tracy.hpp>
#include <utility>

namespace Droplet
{
    ShaderResource::ShaderResource(
        ShaderType p_type,
        Slang::ComPtr<slang::IBlob> p_shaderByteCode,
        ShaderReflection p_reflection)
        : m_type(p_type), m_byteCode(p_shaderByteCode), m_reflection(std::move(p_reflection)) {}

    std::unique_ptr<ShaderResource> ShaderResource::CreateFallback()
    {
        ZoneScoped;

        return std::make_unique<ShaderResource>(ShaderType::Vertex, nullptr);
    }

    ShaderResource::ShaderType ShaderResource::GetType() const
    {
        return m_type;
    }

    Slang::ComPtr<slang::IBlob> ShaderResource::GetByteCode() const
    {
        return m_byteCode;
    }

    void ShaderResource::ReleaseRam()
    {
        m_byteCode = nullptr; // ComPtr is reference counted internally so this is safe
    }
}
