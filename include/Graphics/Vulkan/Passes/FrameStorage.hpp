/**
 * @file FrameStorage.hpp
 * @brief Data held by DrawPass that may or may not change per-frame
 * @date 2026-12-08
 */
#pragma once

#pragma once

#include <cstdint>

#include "Common/RenderData.hpp"
#include "Graphics/Render/PreparedFrame.hpp"
#include "Graphics/Vulkan/Resources/PerFrameBuffers.hpp"

namespace Droplet::Common
{
    // placeholder for now
}

namespace Droplet::Graphics::Vulkan
{
    class FrameStorage
    {
    public:
        /// Where this frame's arrays are located/offset in the storage buffer table.
        struct Indices
        {
            std::uint32_t lights = 0;     ///< location of lights
            std::uint32_t lightCount = 0; ///< number of lights to draw
            std::uint32_t materials = 0;  ///< location of materials
            // add more as needed
        };
        
        explicit FrameStorage(PerFrameBuffers& buffers);
        
        Indices Write(std::uint32_t frameSlot, const Render::PreparedFrame &frame)
        {
            return Indices{
                .lights     = m_lights.Write(frameSlot, frame.lights),
                .lightCount = static_cast<std::uint32_t>(frame.lights.size()),
                .materials  = m_materials.Write(frameSlot, frame.materials, ToM)
            };
        }
        
    private:
        // TODO: implement
        Common::MaterialBuffer ToMaterialBufferData( const Common::Materialdata &/**/){
            /// turn renderdata material into gpu data here
        };
        
        PerFrameArray<Common::LightData> m_lights;
        PerFrameArray<Common::MaterialBuffer> m_materials;
    };
}

