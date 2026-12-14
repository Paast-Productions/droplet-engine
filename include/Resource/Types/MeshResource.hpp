#pragma once
#include <resource/IStaticResource.hpp>
#include <Math/Bounds/MeshBVH.hpp>

#include <string>
#include <vector>

namespace Droplet
{
    /// @brief Class for mesh resources.
	class MeshResource : public IStaticResource
	{
		friend class BvhLoader;

	public:
		using VertexAttribute = std::pair<std::string, std::size_t>;
	    
	    /// @brief Creates a fallback instance of a mesh resource (unit cube).
	    /// @return The mesh resource.
	    static std::unique_ptr<MeshResource> CreateFallback();

		/// @brief Sets the mesh data for the resource.
		/// @param p_vertexData The vertex data for the mesh.
		/// @param p_indexData The index data for the mesh.
		/// @param p_vertexByteSize The byte size of a single vertex.
		/// @param p_vertexLayout The vertex layout for the mesh data.
		void SetMeshData(const std::vector<std::byte> &p_vertexData, const std::vector<std::uint32_t> &p_indexData,
						 std::size_t p_vertexByteSize, const std::vector<VertexAttribute> &p_vertexLayout,
						 glm::mat4 p_transform)
		{
			m_vertexData = p_vertexData;
			m_indexData = p_indexData;
			m_vertexByteSize = p_vertexByteSize;
			m_vertexLayout = p_vertexLayout;
			m_transform = p_transform;
		}

		/// @brief Generates a bounding volume hierarchy (BVH) for the mesh resource.
		/// @note This function assumes that the mesh resource has already been loaded and contains valid vertex and index data.
		/// @throw std::runtime_error If the mesh resource does not contain valid vertex or index data, or if the BVH generation fails.
		void GenerateBVH();

		/// @brief Gets the mesh data for the resource.
		/// @return A vector of bytes representing the vertex data for the mesh.
		[[nodiscard]] const std::vector<std::byte>			&GetVertexData() const		{ return m_vertexData; }

		/// @brief Gets the mesh data for the resource.
		/// @return A vector of ints representing the index data for the mesh.
		[[nodiscard]] const std::vector<std::uint32_t>		&GetIndexData() const		{ return m_indexData; }

		/// @brief Gets the byte size of a single vertex in the mesh data.
		/// @return The byte size of a single vertex in the mesh data.
		[[nodiscard]] std::size_t							GetVertexByteSize() const	{ return m_vertexByteSize; }

		/// @brief Gets the vertex layout for the mesh data.
		/// @return A vector of pairs representing the vertex layout for the mesh data. Each pair contains the attribute name and its byte size.
		[[nodiscard]] const std::vector<VertexAttribute>	&GetVertexLayout() const	{ return m_vertexLayout; }

		/// @brief Gets the bounding volume hierarchy (BVH) for the mesh resource.
		/// @return A reference to the BVH for the mesh resource.
		[[nodiscard]] const Math::MeshBVH &GetBVH() const { return m_bvh; }

		/// @brief Finds a vertex attribute in the mesh resource's vertex layout.
		/// @param p_attribute The name of the vertex attribute to find.
		/// @param p_offset The byte offset of the vertex attribute in the vertex data.
		/// @param p_size The byte size of the vertex attribute in the vertex data.
		/// @return True if the vertex attribute was found in the vertex layout, otherwise false.
		[[nodiscard]] bool FindVertexAttribute(const std::string &p_attribute, std::size_t &p_offset, std::size_t &p_size) const;

		[[nodiscard]] const glm::mat4 &GetTransform() const { return m_transform; }

	protected:
		std::vector<std::byte>			m_vertexData{};			// Vertex data
		std::vector<std::uint32_t>		m_indexData{};			// Index data

		std::size_t						m_vertexByteSize = 0;	// Byte size of a single vertex
		std::vector<VertexAttribute>	m_vertexLayout{};		// List of attribute names and their byte sizes

		glm::mat4						m_transform{ 1.0f };	// Transform matrix for the mesh resource

		Math::MeshBVH					m_bvh{};				// Bounding volume hierarchy for the mesh
	};
}
