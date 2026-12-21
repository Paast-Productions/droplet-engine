#pragma once
#include <Math/Bounds/Ray.hpp>
#include <Math/Bounds/Plane.hpp>
#include <Math/Bounds/AABB.hpp>
#include <Math/Bounds/OBB.hpp>
#include <Math/Bounds/Sphere.hpp>
#include <Math/Bounds/Frustum.hpp>
#include <Jolt/Jolt.h>
#include <Jolt/Geometry/AABox.h>
#include <Jolt/Geometry/OrientedBox.h>
#include <Jolt/Geometry/Plane.h>
#include <Jolt/Geometry/Sphere.h>

namespace Droplet::Math
{
	// Utility functions for converting between different bounding volumes.

	[[nodiscard]] JPH::Vec3 ToJPH(const glm::vec3 &p_vector);
	[[nodiscard]] JPH::AABox ToJPH(const AABB &p_aabb);
	[[nodiscard]] JPH::OrientedBox ToJPH(const OBB &p_obb);
	[[nodiscard]] JPH::Sphere ToJPH(const Sphere &p_sphere);
	[[nodiscard]] JPH::Plane ToJPH(const Plane &p_plane);

	[[nodiscard]] OBB AABBToOBB(const AABB &p_aabb);
	[[nodiscard]] AABB OBBToAABB(const OBB &p_obb);
	[[nodiscard]] AABB SphereToAABB(const Sphere &p_sphere);
	[[nodiscard]] AABB FrustumToAABB(const Frustum &p_frustum);
	[[nodiscard]] OBB FrustumToOBB(const Frustum &p_frustum);
}