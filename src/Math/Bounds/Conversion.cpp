#include "Conversion.hpp"

using namespace Droplet::Math;

JPH::Vec3 Droplet::Math::ToJPH(const glm::vec3 &p_vector)
{
	return JPH::Vec3(p_vector.x, p_vector.y, p_vector.z);
}

JPH::AABox Droplet::Math::ToJPH(const AABB &p_aabb)
{
	return JPH::AABox(ToJPH(p_aabb.GetMin()), ToJPH(p_aabb.GetMax()));
}

JPH::OrientedBox Droplet::Math::ToJPH(const OBB &p_obb)
{
	const glm::mat3 &orientation = p_obb.GetOrientation();
	JPH::Mat44 transform(
		JPH::Vec4(ToJPH(orientation[0]), 0.0f),
		JPH::Vec4(ToJPH(orientation[1]), 0.0f),
		JPH::Vec4(ToJPH(orientation[2]), 0.0f),
		ToJPH(p_obb.GetCenter()));

	return JPH::OrientedBox(transform, ToJPH(p_obb.GetExtents()));
}

JPH::Sphere Droplet::Math::ToJPH(const Sphere &p_sphere)
{
	return JPH::Sphere(ToJPH(p_sphere.GetCenter()), p_sphere.GetRadius());
}

JPH::Plane Droplet::Math::ToJPH(const Plane &p_plane)
{
	return JPH::Plane(ToJPH(p_plane.GetNormal()), -p_plane.GetDistance());
}

OBB Droplet::Math::AABBToOBB(const AABB &p_aabb)
{
	return OBB(p_aabb.GetCenter(), p_aabb.GetExtents(), glm::mat3(1.0f));
}

AABB Droplet::Math::OBBToAABB(const OBB &p_obb)
{
	glm::vec3 corners[8]{};
	p_obb.GetCorners(corners);

	return AABB::FromPoints(corners, 8);
}

AABB Droplet::Math::SphereToAABB(const Sphere &p_sphere)
{
	return AABB(p_sphere.GetCenter(), glm::vec3(p_sphere.GetRadius()));
}

AABB Droplet::Math::FrustumToAABB(const Frustum &p_frustum)
{
	// TODO: (BOUNDS) Implement Frustum to AABB conversion
	assert(false);
	return AABB();
}

OBB Droplet::Math::FrustumToOBB(const Frustum &p_frustum)
{
	// TODO: (BOUNDS) Implement Frustum to OBB conversion
	assert(false);
	return OBB();
}
