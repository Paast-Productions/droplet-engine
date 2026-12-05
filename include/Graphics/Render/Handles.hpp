/// @file
/// @brief Handles to GPU-side objects as the render side sees them. API-agnostic, no Vulkan here
/// The scene never sees these, it refers to assets and targets by Guid
#pragma once

#include "core/Handle.hpp"

namespace Droplet::Graphics::Render
{
    struct MeshTag;
    struct TextureTag;
    struct TargetTag;
    struct StorageBufferTag;
    struct ShaderTag;
    struct PipelineTag;

    using MeshHandle = Handle<MeshTag>;
    using TextureHandle = Handle<TextureTag>;
    using TargetHandle = Handle<TargetTag>;
    using StorageBufferHandle = Handle<StorageBufferTag>;
    using ShaderHandle = Handle<ShaderTag>;
    using PipelineHandle = Handle<PipelineTag>;
}