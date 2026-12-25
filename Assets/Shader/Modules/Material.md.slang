/**
* @file Material.md.slang
* @brief The draw's material. its entry in the frame's material buffer must match Common::MaterialData
*/
#language slang 2026

module material;

import "PushConstants.md.slang";
import "View.md.slang";
import "GpuBuffers.md.slang";

public struct Material
{
    public uint4 reserved; // free: the material's parameters
};

public property Material material
{
    get { return LoadElement<Material>(camera.materialBuffer, pc.materialIndex); }
}
