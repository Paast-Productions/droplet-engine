#pragma once

#include "resource/io/AssimpFormat.hpp"
#include "resource/io/GliFormat.hpp"
#include "resource/io/SlangFormat.hpp"
#include "resource/io/FontFormat.hpp"
#include "resource/io/MaterialFormat.hpp"

#include "resource/types/Texture2DResource.hpp"
#include "resource/types/Texture3DResource.hpp"
#include "resource/types/MaterialResource.hpp"
#include "resource/types/AnimationResource.hpp"
#include "resource/types/MeshResource.hpp"
#include "resource/types/SkinnedMeshResource.hpp"
#include "resource/types/ShaderResource.hpp"
#include "resource/types/FontResource.hpp"

#include <json/json.hpp>
#include <iostream>

namespace Droplet
{
    /// @brief Fallback template. If the compiler hits this, load was called on a type that doesn't have a defined
    /// load trait.
    /// @tparam T The resource.
    template<typename T>
    struct ResourceTraits
    {
        static_assert(sizeof(T) == 0, "No traits has been defined for this resource type.");
    };
    
    // --- Textures ---

    /// @brief Resource traits for Texture2DResource.
    template<>
    struct ResourceTraits<Texture2DResource>
    {
        static StaticResourceType GetType()
        {
            return StaticResourceType::Texture2D;
        }
        
        static std::unique_ptr<Texture2DResource> LoadCPU(
            const std::filesystem::path& p_assetPath,
            [[maybe_unused]] const std::string &p_sourceName,
            const nlohmann::json &p_loadSettings)
        {
            try
            {
                return IO::GliFormat::LoadTexture2D(p_assetPath, p_loadSettings);
            }
            catch (std::exception &)
            {
                // TODO: (LOGGING) Log error
                return nullptr;
            }
        }
        
        static std::unique_ptr<Texture2DResource> CreateFallback()
        {
            return Texture2DResource::CreateFallback();
        }
    };
    
    
    // TODO: (RESOURCES) Implement 3D texture traits
    // template<>
    // struct ResourceLoaderTraits<Texture2DResource>
    // {
    //     static std::unique_ptr<Texture3DResource> LoadCPU(
    //          const std::filesystem::path& p_assetPath
    //          const nlohmann::json &p_loadSettings)
    //     {
    //         return GliLoader::LoadTexture3D(p_assetPath, p_loadSettings);
    //     }
    // };
    
    /// @brief Resource traits for MaterialResource.
    template<>
    struct ResourceTraits<MaterialResource>
    {
        static StaticResourceType GetType()
        {
            return StaticResourceType::Material;
        }

        static std::unique_ptr<MaterialResource> LoadCPU(
            const std::filesystem::path &p_assetPath,
            const std::string &p_sourceName,
            const nlohmann::json &p_loadSettings)
        {
            try
            {
                return IO::MaterialFormat::LoadMaterial(p_assetPath, p_sourceName, p_loadSettings);
            }
            catch (const std::exception &exception)
            {
                std::cerr << "[ResourceTraits] Failed to load material '" << p_assetPath << "': "
                          << exception.what() << '\n';
                return nullptr;
            }
        }

        static std::unique_ptr<MaterialResource> CreateFallback()
        {
            return MaterialResource::CreateFallback();
        }
    };
    
    // --- Meshes and Animations ---
    
    /// @brief Resource traits for MeshResource.
    template<>
    struct ResourceTraits<MeshResource>
    {
        static StaticResourceType GetType()
        {
            return StaticResourceType::Mesh;
        }
        
        static std::unique_ptr<MeshResource> LoadCPU(
            const std::filesystem::path &p_assetPath,
            const std::string &p_sourceName,
            const nlohmann::json &p_loadSettings)
        {
            try
            {
                return IO::AssimpFormat::LoadMesh(p_assetPath, p_loadSettings);
            }
            catch (std::exception &)
            {
                // TODO: (LOGGING) Log error
                return nullptr;
            }
        }
        
        static std::unique_ptr<MeshResource> CreateFallback()
        {
            return MeshResource::CreateFallback();
        }
    };
    
    /// @brief Resource traits for SkinnedMeshResource.
    template<>
    struct ResourceTraits<SkinnedMeshResource>
    {
        static StaticResourceType GetType()
        {
            return StaticResourceType::SkinnedMesh;
        }
        
        static std::unique_ptr<SkinnedMeshResource> LoadCPU(
            const std::filesystem::path &p_assetPath,
            const std::string &p_sourceName,
            const nlohmann::json &p_loadSettings)
        {
            try
            {
                return IO::AssimpFormat::LoadSkinnedMesh(p_assetPath, p_loadSettings);
            }
            catch (std::exception &)
            {
                // TODO: (LOGGING) Log error
                return nullptr;
            }
        }
        
        static std::unique_ptr<SkinnedMeshResource> CreateFallback()
        {
            return SkinnedMeshResource::CreateFallback();
        }
    };
    
    /// @brief Resource traits for AnimationResource.
    template<>
    struct ResourceTraits<AnimationResource>
    {
        static StaticResourceType GetType()
        {
            return StaticResourceType::Animation;
        }
        
        static std::unique_ptr<AnimationResource> LoadCPU(
            const std::filesystem::path &p_assetPath,
            const std::string &p_sourceName,
            const nlohmann::json &p_loadSettings)
        {
            try
            {
                return IO::AssimpFormat::LoadAnimation(p_assetPath, p_sourceName, p_loadSettings);
            }
            catch (std::exception &)
            {
                // TODO: (LOGGING) Log error
                return nullptr;
            }
        }
        
        static std::unique_ptr<AnimationResource> CreateFallback()
        {
            return AnimationResource::CreateFallback();
        }
    };
    
    // --- Shaders ---
    
    /// @brief Resource traits for ShaderResource.
    template<>
    struct ResourceTraits<ShaderResource>
    {
        static StaticResourceType GetType()
        {
            return StaticResourceType::Shader;
        }
        
        static std::unique_ptr<ShaderResource> LoadCPU(
            const std::filesystem::path &p_assetPath,
            const std::string &p_sourceName,
            const nlohmann::json &p_loadSettings)
        {
            try
            {
                return IO::SlangFormat::CompileAndLoad(p_assetPath, p_loadSettings);
            }
            catch (std::exception &)
            {
                // TODO: (LOGGING) Log error
                return nullptr;
            }
        }
        
        static std::unique_ptr<ShaderResource> CreateFallback()
        {
            return ShaderResource::CreateFallback();
        }
    };
    
    template<>
    struct ResourceTraits<FontResource>
    {
        static StaticResourceType GetType()
        {
            return StaticResourceType::Font;
        }
        
        static std::unique_ptr<FontResource> LoadCPU(
           const std::filesystem::path &p_assetPath,
           const std::string &p_sourceName,
           const nlohmann::json &p_loadSettings)
        {
            try
            {
                return IO::FontFormat::LoadFont(p_assetPath);
            }
            catch (std::exception &)
            {
                // TODO: Log error
                return nullptr;
            }
        }
        
        static std::unique_ptr<FontResource> CreateFallback()
        {
            return FontResource::CreateFallback();
        }
    };
}