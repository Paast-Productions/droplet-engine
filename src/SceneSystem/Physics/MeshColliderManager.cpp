#include <MeshColliderManager.hpp>

#include <resource/types/MeshResource.hpp>
#include <resource/ResourceManager.hpp>

using namespace Droplet;

MeshColliderManager::MeshColliderManager()
{
    ResourceManager::GetInstance().RegisterReloadCallback([this](GUID p_guid)
    {
        OnMeshReloaded(p_guid);
    });
}

void MeshColliderManager::OnMeshReloaded(const GUID p_guid)
{
    ResourceManager &resourceManager = ResourceManager::GetInstance();

    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    auto cacheIt = m_shapeSettings.find(p_guid);
    if (cacheIt == m_shapeSettings.end() || resourceManager.GetState(p_guid) != ResourceState::Ready)
    {
        return; // Not cached, or the reload failed and the old shape stays
    }

    if (const MeshResource *mesh = resourceManager.GetResource<MeshResource>(p_guid))
    {
        cacheIt->second.meshShapeSettings = CreateMeshShapeSettings(mesh);
    }
}

JPH::MeshShapeSettings MeshColliderManager::GetMeshSettings(const GUID p_guid)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    
    if (m_shapeSettings.contains(p_guid))
    {
        m_shapeSettings[p_guid].AddRef();
        return m_shapeSettings[p_guid].meshShapeSettings;
    }
    
    StaticResourceHandle<MeshResource> meshHandle = ResourceManager::GetInstance().LoadResource<MeshResource>(p_guid, [this](StaticResourceHandle<MeshResource> p_handle)
    {
        std::lock_guard<std::recursive_mutex> callbackLock(m_mutex);
        m_shapeSettings[p_handle.GetGUID()].meshShapeSettings = CreateMeshShapeSettings(p_handle.Get());
        m_shapeSettings[p_handle.GetGUID()].AddRef();
    });
    
    return m_shapeSettings[p_guid].meshShapeSettings;
}

void MeshColliderManager::UnloadMeshSetting(const GUID p_guid)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    
    if (!m_shapeSettings.contains(p_guid))
    {
        return;
    }
    
    m_shapeSettings[p_guid].Release();
    if (m_shapeSettings[p_guid].GetRefCount() == 0)
    {
        m_shapeSettings.erase(p_guid);
    }
}

JPH::MeshShapeSettings MeshColliderManager::CreateMeshShapeSettings(const MeshResource *p_mesh)
{
    // Make a Jolt array for vertices
    const std::size_t C_BYTES_PER_VERTEX = p_mesh->GetVertexByteSize();
    const std::size_t C_VERTEX_COUNT = p_mesh->GetVertexData().size() / C_BYTES_PER_VERTEX;
	
    JPH::VertexList joltVertices{};
    joltVertices.reserve(C_VERTEX_COUNT);
	
    std::vector<std::byte> vertexData = p_mesh->GetVertexData();
    for (std::size_t i = 0; i < C_VERTEX_COUNT; i++)
    {
        JPH::Float3 pos;
        std::memcpy(&pos, vertexData.data() + i * C_BYTES_PER_VERTEX, sizeof(JPH::Float3));
		
        joltVertices.emplace_back(pos);
    }

    // Make a Jolt array for triangles based of indices
    JPH::IndexedTriangleList triangles;
    std::vector<std::uint32_t> indexData = p_mesh->GetIndexData();
    std::size_t nrOfIndices = indexData.size();
    for (std::size_t i = 0; i < nrOfIndices; i += 3)
    {
        triangles.emplace_back(
            indexData[i],
            indexData[i + 1],
            indexData[i + 2]
        );
    }

    return JPH::MeshShapeSettings(std::move(joltVertices), std::move(triangles));
}