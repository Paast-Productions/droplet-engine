/**
 * @file FrameStorage.hpp
 * @brief Data held by DrawPass that may or may not change per-frame
 * @date 2026-12-08
 */
#pragma once

#include <cstdint>

#include "Common/RenderData.hpp"
#include "Graphics/Render/PreparedFrame.hpp"
#include "Graphics/Vulkan/Resources/PerFrameBuffers.hpp"

namespace Droplet::Graphics::Vulkan
{
    /**
     * @brief Contains storage buffer indices for the scene pass' frame
     * 
     */
    class FrameStorage
    {
    public:
        /// Where this frame's arrays are located/offset in the storage buffer table.
        struct Indices
        {
            std::uint32_t lights {0};     ///< storage buffer index of lights
            std::uint32_t lightCount {0}; ///< number of lights to draw
            std::uint32_t materials {0};  ///< storage buffer index of materials

            // TODO: add more as needed
        };
        
        /// @param buffers belongs to device, must outline this
        explicit FrameStorage(PerFrameBuffers& buffers)
        :
        m_lights(buffers),
        m_materials(buffers)
        {   
        }
        
        /**
         * @brief Writes this frame's arrays into the frame slot's copies 
         * @param frameSlot Frame slot being prepared 
         * @param frame  What Prepare made of this frame
         * @return Indices where arrays are located this frame 
         */
        Indices Write(std::uint32_t frameSlot, const Render::PreparedFrame &frame)
        {
            return {
                .lights     = m_lights.Write(frameSlot, frame.lights),
                .lightCount = static_cast<std::uint32_t>(frame.lights.size()),
                .materials  = m_materials.Write(frameSlot, frame.materials)
            };
        }
        
    private:
        
        PerFrameArray<Common::LightData> m_lights;
        PerFrameArray<Common::MaterialData> m_materials;
    };
}

