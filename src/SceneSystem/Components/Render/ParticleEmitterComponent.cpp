#include "Render/ParticleEmitterComponent.hpp"

#include <SceneSystem/Node.hpp>
#include <SceneSystem/Scene.hpp>
#include <SceneSystem/Serialization/SerializationContext.hpp>
#include <Time.hpp>
#include <resource/ResourceManager.hpp>
#include <SceneSystem/SceneResourceLoad.hpp>
#include <Editor/ResourceSlot.hpp>
#include <Editor/ImGuiCurve.hpp>
#include <Graphics/Debug/DebugDraw.hpp>
#include <Math/Bounds/Sphere.hpp>
#include <Math/Bounds/AABB.hpp>
#include <Math/Bounds/OBB.hpp>
#include <cmath>
#include <algorithm>
#include <cstddef>
#include <cstring>
#include <span>
#include <unordered_map>
#include <print>
#include <Compute/ComputeSystem.hpp>
#include <NodeSlot.hpp>
#include <Core/ThreadPool.hpp>
#include <unordered_set>

using namespace Droplet;
using namespace Droplet::Math;
using namespace Droplet::Scene;
using namespace Droplet::Graphics;
using namespace Droplet::Common;

namespace
{
	glm::vec3 NormalizeOr(const glm::vec3 &p_v, const glm::vec3 &p_fallback)
	{
		return glm::length(p_v) > 1e-6f ? glm::normalize(p_v) : p_fallback;
	}

	/// @brief Any unit vector perpendicular to p_axis (which must be normalized)
	glm::vec3 AnyPerpendicular(const glm::vec3 &p_axis)
	{
		const glm::vec3 helper = std::abs(p_axis.y) < 0.999f ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(1.0f, 0.0f, 0.0f);
		return glm::normalize(glm::cross(p_axis, helper));
	}

	/// @brief Linearly interpolates the color stops at p_t. Stops must be sorted by time.
	glm::vec4 EvaluateGradient(const std::vector<ParticleEmitterComponent::ColorStop> &p_stops, float p_t)
	{
		if (p_stops.empty())
			return glm::vec4(1.0f);
		if (p_t <= p_stops.front().time)
			return p_stops.front().color;

		for (std::size_t i = 1; i < p_stops.size(); ++i)
		{
			const ParticleEmitterComponent::ColorStop &b = p_stops[i];
			if (p_t < b.time)
			{
				const ParticleEmitterComponent::ColorStop &a = p_stops[i - 1];
				const float span = b.time - a.time;
				const float u = span > 0.0f ? (p_t - a.time) / span : 1.0f;
				return glm::mix(a.color, b.color, u);
			}
		}
		return p_stops.back().color;
	}

	void SortColorStops(std::vector<ParticleEmitterComponent::ColorStop> &p_stops)
	{
		std::stable_sort(p_stops.begin(), p_stops.end(), [](const auto &a, const auto &b) { return a.time < b.time; });
	}

	struct OrbitSample
	{
		glm::vec3 center;
		glm::vec3 axis;
		float radius;
		float angularSpeed;
		float strength;
		bool gravityOnly;
		float softening;
	};

	/// @brief Pulls a particle onto the orbit ring of p_orbit and steers its velocity around the axis
	void ApplyOrbit(const OrbitSample &p_orbit, const glm::vec3 &p_position, glm::vec3 &p_velocity, float p_deltaTime)
	{
		if (p_orbit.gravityOnly)
		{
			// Softened inverse-square attraction towards the centre, without any orbit ring or steering
			const glm::vec3 toCenter = p_orbit.center - p_position;
			const float softening = std::max(p_orbit.softening, 0.01f);
			const float softenedSq = glm::dot(toCenter, toCenter) + softening * softening;
			p_velocity += toCenter * (p_orbit.strength / (softenedSq * std::sqrt(softenedSq)) * p_deltaTime);
			return;
		}

		const glm::vec3 offset = p_position - p_orbit.center;
		const float along = glm::dot(offset, p_orbit.axis);
		const glm::vec3 planar = offset - p_orbit.axis * along;
		const float dist = glm::length(planar);
		const glm::vec3 radial = dist > 1e-4f ? planar / dist : AnyPerpendicular(p_orbit.axis);
		const glm::vec3 tangent = glm::cross(p_orbit.axis, radial);

		// Gain is capped so explicit integration stays stable for large time steps
		const float gain = std::min(p_orbit.strength, 0.5f / p_deltaTime);
		const float tangentialSpeed = glm::dot(p_velocity, tangent);
		const glm::vec3 acceleration =
			(-radial * (dist - p_orbit.radius) - p_orbit.axis * along) * gain +
			tangent * (p_orbit.angularSpeed * dist - tangentialSpeed) * gain;
		p_velocity += acceleration * p_deltaTime;
	}

	/// @brief Smooth, time-varying pseudo-random force field
	glm::vec3 SampleTurbulence(const glm::vec3 &p_position, float p_time, float p_frequency)
	{
		return glm::vec3(
			std::sin(p_position.y * p_frequency + p_time * 1.3f),
			std::sin(p_position.z * p_frequency + 1.7f + p_time * 1.1f),
			std::sin(p_position.x * p_frequency + 3.1f + p_time * 0.9f));
	}

	/// @brief The shader a particle stage uses when none is chosen: the renderer's particle shaders by display name
	GUID ParticleShaderOrDefault(GUID p_chosen, const char *p_defaultName)
	{
		if (p_chosen != C_INVALID_GUID)
			return p_chosen;
		if (MetaEntry entry; ResourceManager::GetInstance().GetResourceMetaEntry(std::string(p_defaultName), entry))
			return entry.guid;
		return C_INVALID_GUID;
	}
}

ParticleEmitterComponent::ParticleEmitterComponent()
{
	m_particles.reserve(m_maxParticles);

	if (EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::EditorFlags))
	{
		// Set default resources

		ResourceManager &rsMan = ResourceManager::GetInstance();
		MetaEntry entry;

		// Texture
		if (rsMan.GetResourceMetaEntry("White", entry))
		{
			SetTextureGUID(entry.guid);
		}

		// Vertex Shader
		if (rsMan.GetResourceMetaEntry("Particle.VS", entry))
		{
			SetVSGUID(entry.guid);
		}

		// Geometry Shader
		if (rsMan.GetResourceMetaEntry("Particle.GS", entry))
		{
			SetGSGUID(entry.guid);
		}

		// Fragment Shader
		if (rsMan.GetResourceMetaEntry("Particle.FS", entry))
		{
			SetFSGUID(entry.guid);
		}
	}
}

ParticleEmitterComponent::ScalarCurve ParticleEmitterComponent::MakeDefaultCurve(float value)
{
	ScalarCurve curve;
	curve.type = Math::Curves::CurveType::Linear;
	curve.points = {
		{ glm::vec2(0.0f, value), glm::vec2(0.0f, value), glm::vec2(0.0f, value) },
		{ glm::vec2(1.0f, value), glm::vec2(1.0f, value), glm::vec2(1.0f, value) }
	};
	return curve;
}

void ParticleEmitterComponent::SortAlongVector(const glm::vec3 &p_vec, int p_iterations)
{
	for (int iter = 0; iter < p_iterations; ++iter)
	{
		bool swapped = false;
		for (std::size_t i = 1; i < m_particles.size(); ++i)
		{
			const float dotPrev = glm::dot(m_particles[i - 1].position, p_vec);
			const float dotCurr = glm::dot(m_particles[i].position, p_vec);
			if (dotPrev < dotCurr)
			{
				std::swap(m_particles[i - 1], m_particles[i]);
				swapped = true;
			}
		}
		if (!swapped)
			break;
	}
}

bool ParticleEmitterComponent::OnSeenByCamera(const Droplet::Common::Camera &p_camera)
{
	if (!m_wasSeenLastFrame)
	{
		m_wasSeenLastFrame = true;
	}

	return true;
}

void ParticleEmitterComponent::StartImpl()
{
	SetRenderable();

	if (m_playOnAwake)
		Play();
}

void ParticleEmitterComponent::Play()
{
	// Resuming from pause continues the sequence; a fresh play restarts it so the same seed gives the same result.
	// Also restarts a non-looping emitter that already expired, whose timers would otherwise end it immediately.
	if (!m_paused)
	{
		Stop(false);
		if (m_randomSeedEachPlay)
			SetRandomSeed(std::random_device{}() & 0x7FFFFFFFu);
		else
			m_random.seed(m_randomSeed);
		RollEmissionRate();
	}
	m_skipSeenCullingTime = 0.0f;
	m_paused = false;
	m_playing = true;
	// Movement made while stopped or paused should not count as emitter travel
	m_hasLastOwnerPosition = false;
	m_emitterVelocity = glm::vec3(0.0f);
}

void ParticleEmitterComponent::Pause()
{
	m_paused = true;
	m_playing = false;
}

void ParticleEmitterComponent::Stop(bool clearParticles)
{
	m_playing = false;
	m_paused = false;
	m_playInEditor = false;
	m_systemTime = 0.0f;
	m_delayElapsed = 0.0f;
	m_emissionAccumulator = 0.0f;
	m_updateAccumulator = 0.0f;
	m_turbulenceTime = 0.0f;
	m_skipSeenCullingTime = 0.0f;
	ResetBurstTriggers();
	if (clearParticles || m_clearOnStop)
		m_particles.clear();
}

void ParticleEmitterComponent::SetPlaying(bool playing)
{
	if (playing)
		Play();
	else
		Pause();
}

void ParticleEmitterComponent::Emit(uint32_t count)
{
	if (m_particles.capacity() < m_maxParticles)
		m_particles.reserve(m_maxParticles);
	const uint32_t available = m_maxParticles - static_cast<uint32_t>(m_particles.size());
	for (uint32_t i = 0; i < count && i < available; ++i)
		SpawnParticle();
}

void ParticleEmitterComponent::AddVelocity(const glm::vec3 &velocity)
{
	ReadParticleUpdateFromWorker();
	for (Particle &particle : m_particles)
	{
		particle.velocity += velocity;
	}
}

void ParticleEmitterComponent::AddVelocityTowardsPoint(const glm::vec3 &point, float strength)
{
	ReadParticleUpdateFromWorker();
	for (Particle &particle : m_particles)
	{
		glm::vec3 direction = glm::normalize(point - particle.position);
		particle.velocity += direction * strength;
	}
}

void ParticleEmitterComponent::SetCollisionRaycastEnabled(bool enabled)
{
	ReadParticleUpdateFromWorker();
	if (m_collisionRaycastEnabled == enabled)
		return;

	m_collisionRaycastEnabled = enabled;
	for (Particle &particle : m_particles)
		particle.hasLastRaycastPosition = false;
}
void ParticleEmitterComponent::SetCollisionRaycastFrequency(float raycastsPerSecond)
{
	ReadParticleUpdateFromWorker();
	m_collisionRaycastFrequency = std::max(0.01f, raycastsPerSecond);
	if (m_collisionRaycastEnabled)
	{
		const float interval = 1.0f / m_collisionRaycastFrequency;
		for (Particle &particle : m_particles)
			particle.raycastTimer = RandomFloat(0.0f, interval);
	}
}
void ParticleEmitterComponent::SetMaxParticles(uint32_t maxParticles)
{
	m_maxParticles = std::max(1u, maxParticles);
	m_particles.reserve(m_maxParticles);
	if (m_particles.size() > m_maxParticles)
		m_particles.resize(m_maxParticles);
}
void ParticleEmitterComponent::SetEmissionRateRange(const FloatRange &range)
{
	const float min = std::max(0.0f, range.min);
	m_emissionRateRange = { min, std::max(min, range.max) };
	RollEmissionRate();
}

void ParticleEmitterComponent::SetRandomSeed(uint32_t seed)
{
	m_randomSeed = seed;
	m_random.seed(m_randomSeed);
}

void ParticleEmitterComponent::SetColorOverLifetime(std::vector<ColorStop> stops)
{
	m_colorOverLifetime = std::move(stops);
	if (m_colorOverLifetime.empty())
		m_colorOverLifetime = { { 0.0f, glm::vec4(1.0f) }, { 1.0f, glm::vec4(1.0f) } };
	SortColorOverLifetime();
}

void ParticleEmitterComponent::SortColorOverLifetime()
{
	for (ColorStop &stop : m_colorOverLifetime)
		stop.time = std::clamp(stop.time, 0.0f, 1.0f);
	std::stable_sort(m_colorOverLifetime.begin(), m_colorOverLifetime.end(),
		[](const ColorStop &a, const ColorStop &b) { return a.time < b.time; });
}

void ParticleEmitterComponent::AddBurst(float time, uint32_t count)
{
	m_bursts.push_back({ std::max(0.0f, time), std::max(1u, count), false });
	std::sort(m_bursts.begin(), m_bursts.end(), [](const Burst &a, const Burst &b) { return a.time < b.time; });
}
void ParticleEmitterComponent::ClearBursts()
{
	m_bursts.clear();
}

void ParticleEmitterComponent::SetVSGUID(GUID guid)
{
	m_vs = ResourceManager::GetInstance().LoadResource<ShaderResource>(guid);
	if (MetaEntry entry; ResourceManager::GetInstance().GetResourceMetaEntry(guid, entry))
		m_vsDisplayName = entry.displayName;
}

void ParticleEmitterComponent::SetGSGUID(GUID guid)
{
	m_gs = ResourceManager::GetInstance().LoadResource<ShaderResource>(guid);
	if (MetaEntry entry; ResourceManager::GetInstance().GetResourceMetaEntry(guid, entry))
		m_gsDisplayName = entry.displayName;
}

void ParticleEmitterComponent::SetFSGUID(GUID guid)
{
	m_fs = ResourceManager::GetInstance().LoadResource<ShaderResource>(guid);
	if (MetaEntry entry; ResourceManager::GetInstance().GetResourceMetaEntry(guid, entry))
		m_fsDisplayName = entry.displayName;
}

void ParticleEmitterComponent::SetTextureGUID(GUID guid)
{
	m_texture = LoadTrackedResource<Texture2DResource>(TryGetScene(), guid);
	if (MetaEntry entry; ResourceManager::GetInstance().GetResourceMetaEntry(guid, entry))
		m_textureDisplayName = entry.displayName;
}

float ParticleEmitterComponent::RandomFloat(float min, float max)
{
	if (max < min)
		std::swap(min, max);
	std::uniform_real_distribution<float> distribution(min, max);
	return distribution(m_random);
}

void ParticleEmitterComponent::RollEmissionRate()
{
	m_activeEmissionRate = m_randomizeEmissionRate
		? RandomFloat(m_emissionRateRange.min, m_emissionRateRange.max)
		: m_emissionRate;
}

glm::vec3 ParticleEmitterComponent::RandomUnitSphere()
{
	const float z = RandomFloat(-1.0f, 1.0f);
	const float angle = RandomFloat(0.0f, glm::two_pi<float>());
	const float radius = std::sqrt(std::max(0.0f, 1.0f - z * z));
	return glm::vec3(radius * std::cos(angle), radius * std::sin(angle), z);
}

glm::vec4 ParticleEmitterComponent::RandomStartColor()
{
	switch (m_startColorMode)
	{
	case StartColorMode::Lerp:
		return glm::mix(m_startColorRange.min, m_startColorRange.max, RandomFloat(0.0f, 1.0f));
	case StartColorMode::SphericalLerp:
	{
		glm::vec4 start = m_startColorRange.min;
		glm::vec4 end = m_startColorRange.max;
		const float startLength = glm::length(start);
		const float endLength = glm::length(end);
		if (startLength <= 0.0001f || endLength <= 0.0001f)
			return glm::mix(start, end, RandomFloat(0.0f, 1.0f));

		start /= startLength;
		end /= endLength;
		float dot = std::clamp(glm::dot(start, end), -1.0f, 1.0f);
		const float t = RandomFloat(0.0f, 1.0f);
		if (dot > 0.9995f)
			return glm::normalize(glm::mix(start, end, t));
		if (dot < -0.9995f)
			return glm::mix(m_startColorRange.min, m_startColorRange.max, t);

		const float theta = std::acos(dot);
		const float sinTheta = std::sin(theta);
		const glm::vec4 result =
			(std::sin((1.0f - t) * theta) / sinTheta) * start +
			(std::sin(t * theta) / sinTheta) * end;
		return glm::clamp(glm::normalize(result), glm::vec4(0.0f), glm::vec4(1.0f));
	}
	case StartColorMode::RandomPerComponent:
	default:
		return glm::vec4(
			RandomFloat(m_startColorRange.min.r, m_startColorRange.max.r),
			RandomFloat(m_startColorRange.min.g, m_startColorRange.max.g),
			RandomFloat(m_startColorRange.min.b, m_startColorRange.max.b),
			RandomFloat(m_startColorRange.min.a, m_startColorRange.max.a));
	}
}

glm::vec3 ParticleEmitterComponent::RandomDirectionInCone(const glm::vec3 &p_axis, float p_spreadDegrees)
{
	const float cosMax = std::cos(glm::radians(std::clamp(p_spreadDegrees, 0.0f, 180.0f)));
	const float z = RandomFloat(cosMax, 1.0f);
	const float angle = RandomFloat(0.0f, glm::two_pi<float>());
	const float planar = std::sqrt(std::max(0.0f, 1.0f - z * z));
	const glm::vec3 tangent = AnyPerpendicular(p_axis);
	const glm::vec3 bitangent = glm::cross(p_axis, tangent);
	return tangent * (planar * std::cos(angle)) + bitangent * (planar * std::sin(angle)) + p_axis * z;
}

glm::vec4 ParticleEmitterComponent::EvaluateColorOverLifetime(float normalizedTime) const
{
	return EvaluateGradient(m_colorOverLifetime, normalizedTime);
}

glm::vec3 ParticleEmitterComponent::RandomDirectionForEmission()
{
	switch (m_emissionShape)
	{
	case EmissionShape::Sphere:
	case EmissionShape::SphereShell:
	case EmissionShape::Hemisphere:
	case EmissionShape::HemisphereShell:
	case EmissionShape::Circle:
	case EmissionShape::CircleShell:
		return RandomUnitSphere();

	case EmissionShape::Cone:
	{
		const float coneAngle = glm::radians(m_coneAngle);
		const float z = std::cos(RandomFloat(0.0f, coneAngle));
		const float angle = RandomFloat(0.0f, glm::two_pi<float>());
		const float planar = std::sin(std::acos(z));
		return glm::normalize(glm::vec3(planar * std::cos(angle), planar * std::sin(angle), z));
	}

	case EmissionShape::Box:
		return RandomUnitSphere();

	default:
		return RandomUnitSphere();
	}
}

glm::vec3 ParticleEmitterComponent::RandomPointInEmissionVolume()
{
	// Uniform sampling of the region covered by the emission shape
	switch (m_emissionShape)
	{
	case EmissionShape::Sphere:
	case EmissionShape::SphereShell:
		return RandomUnitSphere() * (m_shapeRadius * std::cbrt(RandomFloat(0.0f, 1.0f)));

	case EmissionShape::Hemisphere:
	case EmissionShape::HemisphereShell:
	{
		glm::vec3 point = RandomUnitSphere() * (m_shapeRadius * std::cbrt(RandomFloat(0.0f, 1.0f)));
		point.z = std::abs(point.z);
		return point;
	}

	case EmissionShape::Box:
		return {
			RandomFloat(-m_shapeBoxSize.x, m_shapeBoxSize.x) * 0.5f,
			RandomFloat(-m_shapeBoxSize.y, m_shapeBoxSize.y) * 0.5f,
			RandomFloat(-m_shapeBoxSize.z, m_shapeBoxSize.z) * 0.5f
		};

	case EmissionShape::Cone:
		return RandomDirectionForEmission() * RandomFloat(0.0f, m_shapeRadius);

	case EmissionShape::Circle:
	case EmissionShape::CircleShell:
	{
		const float angle = RandomFloat(0.0f, glm::two_pi<float>());
		const float distance = m_shapeRadius * std::sqrt(RandomFloat(0.0f, 1.0f));
		return { distance * std::cos(angle), distance * std::sin(angle), 0.0f };
	}

	case EmissionShape::Point:
	default:
		return glm::vec3(0.0f);
	}
}

void ParticleEmitterComponent::SpawnParticle()
{
	if (m_particles.size() >= m_maxParticles)
		return;

	glm::vec3 localPosition(0.0f);
	glm::vec3 direction(0.0f, 1.0f, 0.0f);

	switch (m_emissionShape)
	{
	case EmissionShape::Sphere:
		localPosition = RandomUnitSphere() * std::sqrt(RandomFloat()) * m_shapeRadius;
		direction = glm::normalize(localPosition);
		break;

	case EmissionShape::SphereShell:
		localPosition = glm::normalize(RandomUnitSphere()) * m_shapeRadius;
		direction = glm::normalize(localPosition);
		break;

	case EmissionShape::Hemisphere:
		localPosition = RandomUnitSphere() * std::sqrt(RandomFloat()) * m_shapeRadius;
		localPosition.z = std::abs(localPosition.z);
		direction = glm::normalize(localPosition);
		break;

	case EmissionShape::HemisphereShell:
		localPosition = glm::normalize(RandomUnitSphere()) * m_shapeRadius;
		localPosition.z = std::abs(localPosition.z);
		direction = glm::normalize(localPosition);
		break;

	case EmissionShape::Box:
		localPosition = {
			RandomFloat(-m_shapeBoxSize.x, m_shapeBoxSize.x) * 0.5f,
			RandomFloat(-m_shapeBoxSize.y, m_shapeBoxSize.y) * 0.5f,
			RandomFloat(-m_shapeBoxSize.z, m_shapeBoxSize.z) * 0.5f
		};
		direction = RandomUnitSphere();
		break;

	case EmissionShape::Cone:
		localPosition = glm::vec3(0.0f);
		direction = RandomDirectionForEmission();
		break;

	case EmissionShape::Circle:
		direction = RandomUnitSphere();
		localPosition = glm::normalize(glm::vec3(direction.x, direction.y, 0.0f)) * std::sqrt(RandomFloat()) * m_shapeRadius;
		break;

	case EmissionShape::CircleShell:
		direction = RandomUnitSphere();
		localPosition = glm::normalize(glm::vec3(direction.x, direction.y, 0.0f)) * m_shapeRadius;
		break;

	case EmissionShape::Point:
	default:
		direction = RandomUnitSphere();
		break;
	}

	if (m_directionMode == DirectionMode::Fixed)
		direction = RandomDirectionInCone(NormalizeOr(m_direction, glm::vec3(0.0f, 1.0f, 0.0f)), m_directionSpread);
	else if (m_directionMode == DirectionMode::Random)
		direction = NormalizeOr(RandomUnitSphere(), glm::vec3(0.0f, 1.0f, 0.0f));

	const bool aimed = m_directionMode == DirectionMode::TowardsPoint || m_directionMode == DirectionMode::RandomPointInShape;
	glm::vec3 targetLocal = m_targetPoint;
	if (m_directionMode == DirectionMode::RandomPointInShape)
		targetLocal = RandomPointInEmissionVolume();

	glm::vec3 worldDirection = glm::normalize(direction);
	glm::vec3 worldPosition = localPosition;
	glm::vec3 worldTarget = targetLocal;
	if (GetOwner() && m_simulationSpace == SimulationSpace::World)
	{
		Transform &transform = GetOwner()->GetTransform();
		const glm::mat3 rotation = glm::mat3(transform.GetRotation(Transform::Space::World));
		const glm::vec3 origin = transform.GetPosition(Transform::Space::World);
		worldPosition = origin + rotation * localPosition;
		worldDirection = glm::normalize(rotation * direction);
		worldTarget = origin + rotation * targetLocal;
	}

	if (aimed)
	{
		// Particles spawning exactly on their target keep the shape's own direction
		const glm::vec3 toTarget = worldTarget - worldPosition;
		if (glm::dot(toTarget, toTarget) > 1e-8f)
			worldDirection = glm::normalize(toTarget);
	}

	const float lifetime = RandomFloat(m_lifetimeRange.min, m_lifetimeRange.max);
	const float speed = RandomFloat(m_speedRange.min, m_speedRange.max);
	const glm::vec4 startColor = RandomStartColor();

	Particle particle{};
	particle.position = worldPosition;
	particle.velocity = worldDirection * speed;
	if (m_simulationSpace == SimulationSpace::World)
		particle.velocity += m_emitterVelocity * m_inheritVelocity;
	float size = RandomFloat(m_sizeRange.min, m_sizeRange.max);
	float aspect = 1.0f;
	// Randomize aspect, avoiding bias towards aspects above 1.0 (ex: range 0.5-1.0 should be the same as 1.0-2.0)
	if (m_aspectRange.min > 0.0f && m_aspectRange.max > 0.0f)
	{
		const float logMin = std::log(m_aspectRange.min);
		const float logMax = std::log(m_aspectRange.max);
		aspect = std::exp(RandomFloat(logMin, logMax));
	}
	particle.baseSize = glm::vec2(size * aspect, size);
	particle.size = particle.baseSize;
	particle.rotation = glm::radians(RandomFloat(m_rotationRange.min, m_rotationRange.max));
	particle.angularVelocity = glm::radians(RandomFloat(m_angularVelocityRange.min, m_angularVelocityRange.max));
	particle.color = startColor;
	particle.baseColor = startColor;
	particle.lifetime = lifetime;
	if (m_particleSheet && m_tileSelection == TileSelection::Random)
		particle.tileRoll = RandomFloat(0.0f, 1.0f);
	particle.id = m_nextParticleId++;

	// Apply initial "over lifetime" effects to the particle so it starts in the correct state
	particle.size = particle.baseSize * EvaluateCurve(m_sizeOverLifetime, 0.0f);
	particle.color = particle.baseColor * EvaluateColorOverLifetime(0.0f);

	m_particles.push_back(particle);
}

glm::vec4 ParticleEmitterComponent::TileUVRect(const Particle &p_particle) const
{
	if (!m_particleSheet)
		return glm::vec4(0.0f, 0.0f, 1.0f, 1.0f);

	const uint64_t columns = std::max(1u, m_sheetColumns);
	const uint64_t rows = std::max(1u, m_sheetRows);
	const uint64_t count = columns * rows;
	const uint64_t rangeMin = std::min(m_tileRange.min, m_tileRange.max);
	const uint64_t rangeMax = std::max(m_tileRange.min, m_tileRange.max);
	const uint64_t span = rangeMax - rangeMin + 1;

	uint64_t tile = m_tileIndex;
	switch (m_tileSelection)
	{
	case TileSelection::Random:
		tile = rangeMin + std::min(static_cast<uint64_t>(p_particle.tileRoll * static_cast<float>(span)), span - 1);
		break;
	case TileSelection::OverLifetime:
	{
		const float normalizedLife = std::clamp(p_particle.age / p_particle.lifetime, 0.0f, 1.0f);
		tile = rangeMin + std::min(static_cast<uint64_t>(normalizedLife * static_cast<float>(span)), span - 1);
		break;
	}
	case TileSelection::Fixed:
	default:
		break;
	}
	tile = std::min(tile, count - 1);

	const float column = static_cast<float>(tile % columns);
	const float row = static_cast<float>(tile / columns);
	return glm::vec4(
		column / static_cast<float>(columns),
		row / static_cast<float>(rows),
		(column + 1.0f) / static_cast<float>(columns),
		(row + 1.0f) / static_cast<float>(rows));
}

float ParticleEmitterComponent::EvaluateCurve(const ScalarCurve &curve, float normalizedTime) const
{
	if (curve.points.empty())
		return 0.0f;

	if (curve.points.size() == 1)
		return curve.points.front().position.y;

	normalizedTime = std::clamp(normalizedTime, 0.0f, 1.0f);
	if (curve.IsInjective())
		return curve.SampleInjective(normalizedTime);

	return curve.SamplePoint(normalizedTime).y;
}

void ParticleEmitterComponent::UpdateEmitter(float deltaTime)
{
	ReadParticleUpdateFromWorker();

	m_skipSeenCullingTime += deltaTime;
	bool skipUnseen = m_culledDbg = m_pauseIfUnseen && !m_wasSeenLastFrame;
	if (skipUnseen && m_skipSeenCullingTime > 1.0f)
	{
		return;
	}

	m_updateAccumulator += deltaTime;
	const float updateInterval = m_updateRate > 0.0f ? 1.0f / m_updateRate : 0.0f;
	if (m_updateAccumulator < updateInterval)
	{
		return;
	}

	// Simulate the accumulated time in one step so motion, emission and particle ageing stay consistent
	deltaTime = m_updateAccumulator;
	m_updateAccumulator = 0.0f;

	deltaTime *= m_timeScale;

	const glm::vec3 displacement = UpdateOwnerMotion(deltaTime);
	UpdateParticles(deltaTime);

	if (!m_playing)
		return;

#ifdef _EDITOR
	if (!EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::InPlayMode) && !m_playInEditor)
		return;
#endif

	if (m_delayElapsed < m_startDelay)
	{
		m_delayElapsed += deltaTime;
		return;
	}

	m_systemTime += deltaTime;
	if (m_systemTime >= m_duration)
	{
		if (m_looping)
		{
			// Reset seed so the same sequence of particles is emitted each loop
			if (m_randomSeedEachPlay)
				SetRandomSeed(std::random_device{}() & 0x7FFFFFFFu);
			else
				m_random.seed(m_randomSeed);

			m_systemTime = std::fmod(m_systemTime, m_duration);
			m_emissionAccumulator = 0.0f;
			RollEmissionRate();
			ResetBurstTriggers();
		}
		else
		{
			m_systemTime = m_duration;
			m_playing = false;
		}
	}

	UpdateBurstEmission();
	const float emissionRate = m_randomizeEmissionRate ? m_activeEmissionRate : m_emissionRate;
	m_emissionAccumulator += emissionRate * deltaTime + m_emissionRateOverDistance * glm::length(displacement);
	uint32_t toEmit = static_cast<uint32_t>(m_emissionAccumulator);
	m_emissionAccumulator -= static_cast<float>(toEmit);
	Emit(toEmit);

	if (auto sortingTarget = m_sortingTargetRef.GetTarget(); sortingTarget && m_sortingIterations > 0)
	{
		SortAlongVector(sortingTarget->GetTransform().GetForward(Transform::Space::World), m_sortingIterations);
	}
}

glm::vec3 ParticleEmitterComponent::UpdateOwnerMotion(float deltaTime)
{
	if (!GetOwner())
	{
		m_emitterVelocity = glm::vec3(0.0f);
		return glm::vec3(0.0f);
	}

	// Scaled deltaTime keeps inherited velocity in the same time base as particle motion
	const glm::vec3 origin = GetOwner()->GetTransform().GetPosition(Transform::Space::World);
	glm::vec3 displacement(0.0f);
	if (m_hasLastOwnerPosition && deltaTime > 0.0f)
	{
		displacement = origin - m_lastOwnerPosition;
		m_emitterVelocity = displacement / deltaTime;
	}
	m_lastOwnerPosition = origin;
	m_hasLastOwnerPosition = true;
	return displacement;
}

void ParticleEmitterComponent::UpdateParticles(float deltaTime)
{
	ZoneScoped;

	// Time from updates that were not simulated (a GPU job still in flight) is simulated now
	deltaTime += m_unsimulatedTime;
	m_unsimulatedTime = 0.0f;

	const glm::vec3 gravity(0.0f, -9.81f * m_gravityModifier, 0.0f);

	// Particles live in simulation space: world space offsets by the owner's rotation and position, local space is raw
	glm::mat3 simRotation(1.0f);
	glm::vec3 simOrigin(0.0f);
	const std::shared_ptr<Node> owner = GetOwner();
	glm::mat4 ownerWorldMatrix(1.0f);
	if (owner)
		ownerWorldMatrix = owner->GetTransform().GetMatrix(Transform::Space::World);
	if (owner && m_simulationSpace == SimulationSpace::World)
	{
		Transform &transform = owner->GetTransform();
		simRotation = glm::mat3(transform.GetRotation(Transform::Space::World));
		simOrigin = transform.GetPosition(Transform::Space::World);
	}
	const auto toWorldPosition = [this, &ownerWorldMatrix](const glm::vec3 &position) {
		if (m_simulationSpace == SimulationSpace::World)
			return position;
		return glm::vec3(ownerWorldMatrix * glm::vec4(position, 1.0f));
	};

	const glm::vec3 acceleration = gravity + simRotation * m_acceleration;

	std::vector<OrbitSample> orbits;
	orbits.reserve(m_orbitPoints.size());
	for (const OrbitPoint &orbit : m_orbitPoints)
	{
		orbits.push_back({
			simOrigin + simRotation * orbit.position,
			simRotation * NormalizeOr(orbit.axis, glm::vec3(0.0f, 1.0f, 0.0f)),
			orbit.radius,
			orbit.angularSpeed,
			orbit.strength,
			orbit.gravityOnly,
			orbit.softening
		});
	}

	m_turbulenceTime += deltaTime;
	const float turbulenceTime = m_turbulenceTime;
	const float turbulenceStrength = m_turbulenceStrength;
	const float turbulenceFrequency = m_turbulenceFrequency;

	const float raycastInterval = 1.0f / m_collisionRaycastFrequency;
	if (m_collisionRaycastEnabled)
	{
		for (Particle &particle : m_particles)
		{
			if (!particle.hasLastRaycastPosition)
			{
				particle.lastRaycastPosition = toWorldPosition(particle.position);
				particle.raycastTimer = RandomFloat(0.0f, raycastInterval);
				particle.hasLastRaycastPosition = true;
			}
		}
	}

	const bool onGpu = m_gpuSimulation && !m_gpuDisabledAfterFailure && IsParticleUpdateShaderReady();
	if (onGpu)
	{
		ReadParticleUpdateFromGpu();
	}
	else
	{
		// the job's time was never applied to the particles, so the CPU path carries it on
		if (m_particleJob)
			m_unsimulatedTime += m_particleJobTime;

		DiscardParticleUpdateOnGpu();
	}

	if (!onGpu)
	{
		if (!m_collisionRaycastEnabled && m_workerThreadUpdates && !m_particles.empty())
		{
			m_workerParticleIds.clear();
			m_workerParticleIds.reserve(m_particles.size());
			for (const Particle &particle : m_particles)
				m_workerParticleIds.push_back(particle.id);

			auto task = std::make_shared<std::packaged_task<std::vector<Particle>()>>(
				[particles = m_particles,
				 deltaTime,
				 acceleration,
				 turbulenceTime,
				 turbulenceStrength,
				 turbulenceFrequency,
				 orbits = std::move(orbits),
				 velocityCurve = m_velocityOverLifetime,
				 sizeCurve = m_sizeOverLifetime,
				 rotationCurve = m_rotationOverLifetime,
				 colorStops = m_colorOverLifetime]() mutable
				{
					const auto evaluateCurve = [](const ScalarCurve &curve, float normalizedTime)
					{
						if (curve.points.empty())
							return 0.0f;
						if (curve.points.size() == 1)
							return curve.points.front().position.y;
						normalizedTime = std::clamp(normalizedTime, 0.0f, 1.0f);
						return curve.IsInjective() ? curve.SampleInjective(normalizedTime) : curve.SamplePoint(normalizedTime).y;
					};

					std::vector<Particle> updatedParticles;
					updatedParticles.reserve(particles.size());
					for (Particle &particle : particles)
					{
						particle.age += deltaTime;
						if (particle.age >= particle.lifetime)
							continue;

						const float normalizedLife = std::clamp(particle.age / particle.lifetime, 0.0f, 1.0f);
						const float velocityMultiplier = evaluateCurve(velocityCurve, normalizedLife);
						particle.velocity += acceleration * deltaTime;
						if (turbulenceStrength > 0.0f)
							particle.velocity += SampleTurbulence(particle.position, turbulenceTime, turbulenceFrequency) * (turbulenceStrength * deltaTime);
						for (const OrbitSample &orbit : orbits)
							ApplyOrbit(orbit, particle.position, particle.velocity, deltaTime);

						particle.position += particle.velocity * velocityMultiplier * deltaTime;
						particle.size = particle.baseSize * evaluateCurve(sizeCurve, normalizedLife);
						particle.color = particle.baseColor * EvaluateGradient(colorStops, normalizedLife);
						particle.rotation += particle.angularVelocity * deltaTime + evaluateCurve(rotationCurve, normalizedLife) * deltaTime;
						updatedParticles.push_back(std::move(particle));
					}
					return updatedParticles;
				});
			m_workerParticleUpdate = task->get_future();
			ThreadPool::GetInstance().PushTask([task]()
			{
				(*task)();
			});
			return;
		}

		//#pragma omp parallel for schedule(static)
		for (std::ptrdiff_t i = 0; i < static_cast<std::ptrdiff_t>(m_particles.size()); ++i)
		{
			Particle &particle = m_particles[static_cast<std::size_t>(i)];

			particle.age += deltaTime;
			if (particle.age < particle.lifetime)
			{
				const float normalizedLife = std::clamp(particle.age / particle.lifetime, 0.0f, 1.0f);
				const float velocityMultiplier = EvaluateCurve(m_velocityOverLifetime, normalizedLife);

				particle.velocity += acceleration * deltaTime;
				if (turbulenceStrength > 0.0f)
					particle.velocity += SampleTurbulence(particle.position, turbulenceTime, turbulenceFrequency) * (turbulenceStrength * deltaTime);
				for (const OrbitSample &orbit : orbits)
					ApplyOrbit(orbit, particle.position, particle.velocity, deltaTime);

				particle.position += particle.velocity * velocityMultiplier * deltaTime;
				particle.size = particle.baseSize * EvaluateCurve(m_sizeOverLifetime, normalizedLife);
				particle.color = particle.baseColor * EvaluateColorOverLifetime(normalizedLife);
				particle.rotation += particle.angularVelocity * deltaTime + EvaluateCurve(m_rotationOverLifetime, normalizedLife) * deltaTime;
			}
		}
	}

	if (m_collisionRaycastEnabled)
	{
		const std::shared_ptr<Scene> scene = TryGetScene();
		std::vector<std::weak_ptr<Node>> ignoredNodes;
		if (owner)
			ignoredNodes.emplace_back(owner);

		for (Particle &particle : m_particles)
		{
			if (particle.age >= particle.lifetime)
				continue;

			particle.raycastTimer += deltaTime;
			if (particle.raycastTimer < raycastInterval)
				continue;
			particle.raycastTimer = std::fmod(particle.raycastTimer, raycastInterval);

			const glm::vec3 currentPosition = toWorldPosition(particle.position);
			const glm::vec3 displacement = currentPosition - particle.lastRaycastPosition;
			const float distance = glm::length(displacement);
			if (scene && distance > 1e-6f)
			{
				const Ray ray(particle.lastRaycastPosition, displacement / distance);
				if (!scene->RaycastNode(ray, nullptr, &ignoredNodes, m_collisionLayerMask, distance).expired())
					particle.age = particle.lifetime;
				particle.lastRaycastPosition = currentPosition;
			}
		}
	}

	std::size_t writeIndex = 0;
	for (std::size_t readIndex = 0; readIndex < m_particles.size(); ++readIndex)
	{
		if (m_particles[readIndex].age < m_particles[readIndex].lifetime)
		{
			if (writeIndex != readIndex)
				m_particles[writeIndex] = m_particles[readIndex];
			++writeIndex;
		}
	}
	m_particles.resize(writeIndex);

	if (onGpu)
		LaunchParticleUpdateOnGpu(deltaTime, acceleration, turbulenceTime, turbulenceStrength, turbulenceFrequency, simRotation, simOrigin);

	m_regenMesh = true;
}

void ParticleEmitterComponent::ReadParticleUpdateFromWorker()
{
	if (!m_workerParticleUpdate.valid())
		return;

	std::vector<Particle> updatedParticles;
	try
	{
		updatedParticles = m_workerParticleUpdate.get();
	}
	catch (...)
	{
		m_workerParticleIds.clear();
		throw;
	}

	std::unordered_set<uint64_t> sourceIds(m_workerParticleIds.begin(), m_workerParticleIds.end());
	std::unordered_map<uint64_t, Particle> updatedById;
	updatedById.reserve(updatedParticles.size());
	for (Particle &particle : updatedParticles)
		updatedById.emplace(particle.id, std::move(particle));

	std::vector<Particle> mergedParticles;
	mergedParticles.reserve(m_particles.size());
	// Particles emitted while the task ran were not in its snapshot and must remain untouched.
	for (const Particle &particle : m_particles)
	{
		if (!sourceIds.contains(particle.id))
		{
			mergedParticles.push_back(particle);
			continue;
		}

		if (auto updated = updatedById.find(particle.id); updated != updatedById.end())
			mergedParticles.push_back(std::move(updated->second));
	}

	m_particles = std::move(mergedParticles);
	m_workerParticleIds.clear();
	m_regenMesh = true;
}

namespace
{
	// Layouts of ParticleUpdate.CS.slang's structs. Only float4 members, so there is no padding to match.
	struct GpuParticle
	{
		glm::vec4 positionAge;  // xyz position, w age
		glm::vec4 velocityLife; // xyz velocity, w lifetime
		glm::vec4 color;
		glm::vec4 baseColor;
		glm::vec4 sizeRotation; // xy size, z rotation, w angular velocity
		glm::vec4 baseSize;     // xy size at spawn
	};

	struct GpuOrbit
	{
		glm::vec4 centerRadius;   // xyz centre, w radius
		glm::vec4 axisSpeed;      // xyz unit axis, w angular speed
		glm::vec4 strengthParams; // x strength, y softening, z gravity only
	};

	struct GpuPushConstants
	{
		uint32_t count;
		uint32_t orbitCount;
		float deltaTime;
		float turbulenceStrength;
		float turbulenceFrequency;
		float turbulenceTime;
		float pad0;
		float pad1;
		glm::vec4 acceleration;
	};

	/// Samples per curve in the lookup table; must match LUT_SIZE in ParticleUpdate.CS.slang
	constexpr std::size_t GPU_LUT_SIZE = 256;
	constexpr uint32_t GPU_WORK_GROUP_SIZE = 64;

	template <class T>
	std::vector<std::byte> ToBytes(const std::vector<T> &p_values)
	{
		const auto *begin = reinterpret_cast<const std::byte *>(p_values.data());
		return std::vector<std::byte>(begin, begin + p_values.size() * sizeof(T));
	}
}

void ParticleEmitterComponent::SetGpuSimulation(bool p_enabled)
{
	m_gpuSimulation = p_enabled;
	m_gpuDisabledAfterFailure = false;
	if (p_enabled && m_particleUpdateShader.GetGUID() == C_INVALID_GUID)
	{
		m_particleUpdateShader = LoadTrackedResource<ShaderResource>(TryGetScene(), ParticleShaderOrDefault(C_INVALID_GUID, "ParticleUpdate.CS"));
	}
}

void ParticleEmitterComponent::LaunchParticleUpdateOnGpu(float p_deltaTime, const glm::vec3 &p_acceleration, float p_turbulenceTime, float p_turbulenceStrength, float p_turbulenceFrequency, const glm::mat3 &p_simRotation, const glm::vec3 &p_simOrigin)
{
	// The previous job's results are applied by the next update; launching again now would integrate twice.
	// Its time is kept for the launch that follows, so nothing is lost while the GPU is busy.
	if (m_particles.empty())
	{
		m_unsimulatedTime = 0.0f;
		return;
	}
	if (m_particleJob)
	{
		m_unsimulatedTime += p_deltaTime;
		return;
	}

	ZoneScoped;

	std::vector<GpuParticle> particles(m_particles.size());
	for (std::size_t i = 0; i < m_particles.size(); ++i)
	{
		const Particle &particle = m_particles[i];
		particles[i] = {
			glm::vec4(particle.position, particle.age),
			glm::vec4(particle.velocity, particle.lifetime),
			particle.color,
			particle.baseColor,
			glm::vec4(particle.size, particle.rotation, particle.angularVelocity),
			glm::vec4(particle.baseSize, 0.0f, 0.0f)
		};
	}

	// Curves and gradient sampled over the normalized lifetime; the shader interpolates between the samples
	std::vector<glm::vec4> curves(4 * GPU_LUT_SIZE);
	for (std::size_t i = 0; i < GPU_LUT_SIZE; ++i)
	{
		const float t = static_cast<float>(i) / static_cast<float>(GPU_LUT_SIZE - 1);
		curves[i] = glm::vec4(EvaluateCurve(m_velocityOverLifetime, t), 0.0f, 0.0f, 0.0f);
		curves[GPU_LUT_SIZE + i] = glm::vec4(EvaluateCurve(m_sizeOverLifetime, t), 0.0f, 0.0f, 0.0f);
		curves[2 * GPU_LUT_SIZE + i] = glm::vec4(EvaluateCurve(m_rotationOverLifetime, t), 0.0f, 0.0f, 0.0f);
		curves[3 * GPU_LUT_SIZE + i] = EvaluateColorOverLifetime(t);
	}

	std::vector<GpuOrbit> orbits;
	for (const OrbitPoint &orbit : m_orbitPoints)
	{
		orbits.push_back({
			glm::vec4(p_simOrigin + p_simRotation * orbit.position, orbit.radius),
			glm::vec4(p_simRotation * NormalizeOr(orbit.axis, glm::vec3(0.0f, 1.0f, 0.0f)), orbit.angularSpeed),
			glm::vec4(orbit.strength, orbit.softening, orbit.gravityOnly ? 1.0f : 0.0f, 0.0f)
		});
	}
	// a buffer cannot be empty; orbitCount tells the shader to ignore it
	if (orbits.empty())
		orbits.emplace_back();

	const GpuPushConstants pushConstants{
		.count = static_cast<uint32_t>(particles.size()),
		.orbitCount = static_cast<uint32_t>(m_orbitPoints.size()),
		.deltaTime = p_deltaTime,
		.turbulenceStrength = p_turbulenceStrength,
		.turbulenceFrequency = p_turbulenceFrequency,
		.turbulenceTime = p_turbulenceTime,
		.pad0 = 0.0f,
		.pad1 = 0.0f,
		.acceleration = glm::vec4(p_acceleration, 0.0f)
	};

	Compute::DispatchDesc desc;
	desc.name = "Particle update";
	desc.shader = m_particleUpdateShader.Get();
	desc.groupCount = { (pushConstants.count + GPU_WORK_GROUP_SIZE - 1) / GPU_WORK_GROUP_SIZE, 1, 1 };
	desc.buffers = {
		{ .binding = 0, .size = particles.size() * sizeof(GpuParticle), .initialData = ToBytes(particles), .readback = true },
		{ .binding = 1, .size = curves.size() * sizeof(glm::vec4), .initialData = ToBytes(curves) },
		{ .binding = 2, .size = orbits.size() * sizeof(GpuOrbit), .initialData = ToBytes(orbits) }
	};
	desc.pushConstants = ToBytes(std::vector<GpuPushConstants>{ pushConstants });

	m_particleJobIds.clear();
	m_particleJobIds.reserve(m_particles.size());
	for (const Particle &particle : m_particles)
		m_particleJobIds.push_back(particle.id);

	try
	{
		// Not waited on here: the next update reads the results, so this update does not stall on the GPU
		m_particleJob = Compute::ComputeSystem::GetInstance().Dispatch(desc);
		m_particleJobTime = p_deltaTime;
	}
	catch (const std::exception &p_exception)
	{
		// This update's time is carried to the CPU path, which runs from the next update on
		std::println("ParticleEmitterComponent: GPU simulation failed, using the CPU instead: {}", p_exception.what());
		DiscardParticleUpdateOnGpu();
		m_unsimulatedTime += p_deltaTime;
		m_gpuDisabledAfterFailure = true;
	}
}

bool ParticleEmitterComponent::IsParticleUpdateShaderReady() const
{
	return m_particleUpdateShader.IsReady() && m_particleUpdateShader.Get();
}

void ParticleEmitterComponent::ReadParticleUpdateFromGpu()
{
	if (!m_particleJob || !m_particleJob->IsComplete())
		return;

	const std::span<const std::byte> result = m_particleJob->GetResult(0);
	std::vector<GpuParticle> gpuParticles(m_particleJobIds.size());
	std::memcpy(gpuParticles.data(), result.data(), result.size());

	// Particles are matched by id: spawns add to the end, and sorting or removing dead ones moves indices
	std::unordered_map<uint64_t, std::size_t> indexById;
	indexById.reserve(m_particleJobIds.size());
	for (std::size_t i = 0; i < m_particleJobIds.size(); ++i)
		indexById.emplace(m_particleJobIds[i], i);

	for (Particle &particle : m_particles)
	{
		const auto found = indexById.find(particle.id);
		if (found == indexById.end())
			continue;

		const GpuParticle &gpu = gpuParticles[found->second];
		particle.position = glm::vec3(gpu.positionAge);
		particle.age = gpu.positionAge.w;
		particle.velocity = glm::vec3(gpu.velocityLife);
		particle.color = gpu.color;
		particle.size = glm::vec2(gpu.sizeRotation);
		particle.rotation = gpu.sizeRotation.z;
	}

	DiscardParticleUpdateOnGpu();
}

void ParticleEmitterComponent::DiscardParticleUpdateOnGpu()
{
	m_particleJob.reset();
	m_particleJobIds.clear();
}

void ParticleEmitterComponent::ResetBurstTriggers()
{
	for (Burst &burst : m_bursts)
		burst.triggered = false;
}

void ParticleEmitterComponent::UpdateBurstEmission()
{
	for (Burst &burst : m_bursts)
	{
		if (!burst.triggered && m_systemTime >= burst.time)
		{
			Emit(burst.count);
			burst.triggered = true;
		}
	}
}

void ParticleEmitterComponent::UpdateImpl()
{
	const float deltaTime = Time::Get().GetDeltaTime();
	UpdateEmitter(deltaTime);
}

void ParticleEmitterComponent::EditorUpdateImpl()
{
	if (!IsActive())
		return;

	const bool inPlayMode = EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::InPlayMode);
	
	if (!inPlayMode)
	{
		const float deltaTime = Time::Get().GetDeltaTime();
		UpdateEmitter(deltaTime);
	}
	
	if (m_uiSelected)
	{
		DrawDebugEmitter();
	}
	
	m_uiSelected = false;
}

void ParticleEmitterComponent::DrawDebugEmitter() const
{
	ZoneScoped;

	using Droplet::Graphics::Debug::DebugDraw;

	glm::vec3 position(0.0f);
	glm::vec3 forward(0.0f, 0.0f, 1.0f);
	glm::vec3 up(0.0f, 1.0f, 0.0f);
	glm::vec3 right(1.0f, 0.0f, 0.0f);
	float radiusScale = 1.0f;

	if (GetOwner())
	{
		Transform &transform = GetOwner()->GetTransform();
		position = transform.GetPosition(Transform::Space::World);
		forward = transform.GetForward(Transform::Space::World);
		up = transform.GetUp(Transform::Space::World);
		right = transform.GetRight(Transform::Space::World);
		const glm::mat4 worldMatrix = transform.GetMatrix(Transform::Space::World);
		radiusScale = std::max({
			glm::length(glm::vec3(worldMatrix[0])),
			glm::length(glm::vec3(worldMatrix[1])),
			glm::length(glm::vec3(worldMatrix[2]))
		});
	}

	const glm::vec4 color(0.25f, 0.75f, 1.0f, 0.75f);
	const float radius = std::max(0.001f, m_shapeRadius * radiusScale);

	switch (m_emissionShape)
	{
	case EmissionShape::Point:
		DebugDraw::DrawSphere(Sphere(position, 0.05f * radiusScale), color, 1, false);
		break;

	case EmissionShape::Sphere:
	case EmissionShape::SphereShell:
		DebugDraw::DrawWireSphere(Sphere(position, radius), color, 24, false);
		break;

	case EmissionShape::Hemisphere:
	case EmissionShape::HemisphereShell:
	{
		DebugDraw::DrawCircle(position, forward, radius, color, 24, false, true);
		DebugDraw::DrawArc(position, -up, right * radius, radius, 180.0f, color, 12, false, true);
		DebugDraw::DrawArc(position, right, up * radius, radius, 180.0f, color, 12, false, true);
		break;
	}

	case EmissionShape::Box:
	{
		if (GetOwner())
		{
			Transform &transform = GetOwner()->GetTransform();
			OBB obb(
				position,
				m_shapeBoxSize * 0.5f,
				glm::mat3(transform.GetRotation(Transform::Space::World)));
			DebugDraw::DrawBox(obb, color, false, true);
		}
		else
		{
			DebugDraw::DrawBox(
				AABB(position, m_shapeBoxSize * 0.5f),
				color,
				false,
				true);
		}
		break;
	}

	case EmissionShape::Cone:
	{
		const float angle = glm::radians(m_coneAngle);
		const float length = radius;
		const float baseRadius = length * std::tan(std::clamp(angle, 0.0f, glm::pi<float>() * 0.49f));
		const glm::vec3 baseCenter = position + forward * length;
		DebugDraw::DrawRay(position, forward * length, color, false);
		DebugDraw::DrawCircle(baseCenter, forward, baseRadius, color, 24, false, true);
		DebugDraw::DrawLine(position, baseCenter + right * baseRadius, color, false);
		DebugDraw::DrawLine(position, baseCenter - right * baseRadius, color, false);
		DebugDraw::DrawLine(position, baseCenter + up * baseRadius, color, false);
		DebugDraw::DrawLine(position, baseCenter - up * baseRadius, color, false);
		break;
	}

	case EmissionShape::Circle:
	case EmissionShape::CircleShell:
		DebugDraw::DrawCircle(position, forward, radius, color, 24, false, true);
		break;
	}

	const glm::mat3 ownerRotation = GetOwner() ? glm::mat3(GetOwner()->GetTransform().GetRotation(Transform::Space::World)) : glm::mat3(1.0f);
	const glm::mat4 worldMatrix = GetOwner() ? GetOwner()->GetTransform().GetMatrix(Transform::Space::World) : glm::mat4(1.0f);

	if (m_directionMode == DirectionMode::Fixed)
	{
		const glm::vec3 dir = NormalizeOr(ownerRotation * NormalizeOr(m_direction, glm::vec3(0.0f, 1.0f, 0.0f)), forward);
		const glm::vec4 directionColor(1.0f, 0.6f, 0.2f, 0.9f);
		const glm::vec3 tip = position + dir * radius;
		DebugDraw::DrawRay(position, dir * radius, directionColor, false);

		if (m_directionSpread > 0.0f)
		{
			const float baseRadius = radius * std::tan(glm::radians(std::min(m_directionSpread, 89.0f)));
			const glm::vec3 perp = AnyPerpendicular(dir);
			const glm::vec3 perp2 = glm::cross(dir, perp);
			DebugDraw::DrawCircle(tip, dir, baseRadius, directionColor, 24, false, true);
			DebugDraw::DrawLine(position, tip + perp * baseRadius, directionColor, false);
			DebugDraw::DrawLine(position, tip - perp * baseRadius, directionColor, false);
			DebugDraw::DrawLine(position, tip + perp2 * baseRadius, directionColor, false);
			DebugDraw::DrawLine(position, tip - perp2 * baseRadius, directionColor, false);
		}
	}

	if (m_directionMode == DirectionMode::TowardsPoint)
	{
		const glm::vec4 targetColor(0.3f, 1.0f, 0.4f, 0.9f);
		const glm::vec3 target = m_simulationSpace == SimulationSpace::World
			? position + ownerRotation * m_targetPoint
			: glm::vec3(worldMatrix * glm::vec4(m_targetPoint, 1.0f));
		DebugDraw::DrawLine(position, target, targetColor, false);
		DebugDraw::DrawSphere(Sphere(target, 0.1f * radiusScale), targetColor, 1, false);
	}

	// Orbit centers and axes follow the same transform rules as the simulation (see UpdateParticles)
	const glm::vec4 orbitColor(1.0f, 0.4f, 0.9f, 0.8f);
	const glm::vec4 gravityColor(0.3f, 0.9f, 1.0f, 0.8f);
	for (const OrbitPoint &orbit : m_orbitPoints)
	{
		glm::vec3 center;
		glm::vec3 axis = NormalizeOr(orbit.axis, glm::vec3(0.0f, 1.0f, 0.0f));
		float orbitRadius = orbit.radius;
		if (m_simulationSpace == SimulationSpace::World)
		{
			center = position + ownerRotation * orbit.position;
			axis = ownerRotation * axis;
		}
		else
		{
			center = glm::vec3(worldMatrix * glm::vec4(orbit.position, 1.0f));
			axis = NormalizeOr(glm::mat3(worldMatrix) * axis, axis);
			orbitRadius *= radiusScale;
		}

		if (orbit.gravityOnly)
		{
			DebugDraw::DrawSphere(Sphere(center, 0.1f * radiusScale), gravityColor, 1, false);
			continue;
		}
		DebugDraw::DrawCircle(center, axis, orbitRadius, orbitColor, 32, false, true);
		DebugDraw::DrawSphere(Sphere(center, 0.05f * radiusScale), orbitColor, 1, false);
	}
}

void ParticleEmitterComponent::QueueRenderImpl()
{
	if (GetOwner() && GetOwner()->GetScene())
	{
		if (m_regenMesh)
		{
			GenerateParticleMesh();
			m_regenMesh = false;
		}

		GetOwner()->GetScene()->QueueRenderable(shared_from_this());
	}

	m_wasSeenLastFrame = false;
}

RenderData ParticleEmitterComponent::GetRenderDataImpl()
{
	Common::RenderData renderData{};
	renderData.dynamicMesh = m_particleMesh;
	renderData.texData.GUID = m_texture.GetGUID();
	renderData.vsData.guid = ParticleShaderOrDefault(m_vs.GetGUID(), "Particle.VS");
	renderData.gsData.guid = ParticleShaderOrDefault(m_gs.GetGUID(), "Particle.GS");
	renderData.fsData.guid = ParticleShaderOrDefault(m_fs.GetGUID(), "Particle.FS");
	renderData.transparent = m_transparent;
	return renderData;
}

void ParticleEmitterComponent::SerializeCurve(nlohmann::json &json, const char *key, const ScalarCurve &curve) const
{
	nlohmann::json curveJson;
	curveJson["type"] = static_cast<int>(curve.type);
	curveJson["points"] = nlohmann::json::array();
	for (const auto &point : curve.points)
	{
		curveJson["points"].push_back({
			{"position", { point.position.x, point.position.y }},
			{"controlPoint1", { point.controlPoint1.x, point.controlPoint1.y }},
			{"controlPoint2", { point.controlPoint2.x, point.controlPoint2.y }}
		});
	}
	json[key] = curveJson;
}

void ParticleEmitterComponent::DeserializeCurve(const nlohmann::json &json, const char *key, ScalarCurve &curve)
{
	if (!json.contains(key))
		return;

	const nlohmann::json &curveJson = json[key];
	if (curveJson.contains("type"))
		curve.type = static_cast<Curves::CurveType>(curveJson["type"].get<int>());

	if (!curveJson.contains("points") || !curveJson["points"].is_array())
		return;

	curve.points.clear();
	for (const nlohmann::json &pointJson : curveJson["points"])
	{
		if (!pointJson.contains("position"))
			continue;
		Curves::Point<glm::vec2> point;
		point.position = glm::vec2(pointJson["position"][0].get<float>(), pointJson["position"][1].get<float>());
		if (pointJson.contains("controlPoint1"))
			point.controlPoint1 = glm::vec2(pointJson["controlPoint1"][0].get<float>(), pointJson["controlPoint1"][1].get<float>());
		if (pointJson.contains("controlPoint2"))
			point.controlPoint2 = glm::vec2(pointJson["controlPoint2"][0].get<float>(), pointJson["controlPoint2"][1].get<float>());
		curve.points.push_back(point);
	}
	if (curve.points.empty())
		curve = MakeDefaultCurve(1.0f);
}

void ParticleEmitterComponent::UpdateBounds(glm::vec3 p_min, glm::vec3 p_max)
{
	// Clamp the min and max values to ensure they are valid
	p_min = glm::min(p_min, p_max);

	OBB obb{};

	obb.center = (p_min + p_max) * 0.5f;
	obb.extents = (p_max - p_min) * 0.5f;

	m_bounds.SetOBB(obb);
	GetTransform().MakePhysicsDirty();

	// Update the largest recorded bounds extents for the emitter
	m_largestRecordedBoundsExtents = glm::max(m_largestRecordedBoundsExtents, obb.extents);
	m_largestRecordedBoundsOffset = glm::max(m_largestRecordedBoundsOffset, obb.center);
}

nlohmann::json ParticleEmitterComponent::SerializeImpl()
{
	nlohmann::json json;

	if (m_sortingTargetRef.GetTarget())
	{
		json["sortingTarget"] = m_sortingTargetRef.GetTarget()->GetID();
	}
	json["sortIterations"] = m_sortingIterations;
	json["duration"] = m_duration;
	json["looping"] = m_looping;
	json["playOnAwake"] = m_playOnAwake;
	json["pauseIfUnseen"] = m_pauseIfUnseen; 
	json["minBoundsExtents"] = { m_minBoundsExtents.x, m_minBoundsExtents.y, m_minBoundsExtents.z };
	json["minBoundsOffset"] = { m_minBoundsOffset.x, m_minBoundsOffset.y, m_minBoundsOffset.z };
	json["startDelay"] = m_startDelay;
	json["timeScale"] = m_timeScale;
	json["updateRate"] = m_updateRate;
	json["collisionRaycastEnabled"] = m_collisionRaycastEnabled;
	json["collisionRaycastFrequency"] = m_collisionRaycastFrequency;
	json["collisionLayerMask"] = static_cast<uint16_t>(m_collisionLayerMask);
	json["maxParticles"] = m_maxParticles;
	json["emissionRate"] = m_emissionRate;
	json["emissionRateOverDistance"] = m_emissionRateOverDistance;
	json["randomizeEmissionRate"] = m_randomizeEmissionRate;
	json["emissionRateRange"] = { m_emissionRateRange.min, m_emissionRateRange.max };
	json["inheritVelocity"] = m_inheritVelocity;
	json["gravityModifier"] = m_gravityModifier;
	json["emissionShape"] = static_cast<int>(m_emissionShape);
	json["simulationSpace"] = static_cast<int>(m_simulationSpace);
	json["startColorMode"] = static_cast<int>(m_startColorMode);
	json["shapeRadius"] = m_shapeRadius;
	json["shapeBoxSize"] = { m_shapeBoxSize.x, m_shapeBoxSize.y, m_shapeBoxSize.z };
	json["coneAngle"] = m_coneAngle;
	json["transparent"] = m_transparent;
	json["gpuSimulation"] = m_gpuSimulation;
	json["workerThreadUpdates"] = m_workerThreadUpdates;
	json["billboardOffset"] = { m_billboardOffset.x, m_billboardOffset.y };
	json["textureGUID"] = GetTextureGUID();
	json["textureDisplayName"] = m_textureDisplayName;
	json["particleSheet"] = m_particleSheet;
	json["sheetColumns"] = m_sheetColumns;
	json["sheetRows"] = m_sheetRows;
	json["tileSelection"] = static_cast<int>(m_tileSelection);
	json["tileIndex"] = m_tileIndex;
	json["tileRange"] = { m_tileRange.min, m_tileRange.max };
	json["vsGUID"] = m_vs.GetGUID();
	json["vsDisplayName"] = m_vsDisplayName;
	json["gsGUID"] = m_gs.GetGUID();
	json["gsDisplayName"] = m_gsDisplayName;
	json["fsGUID"] = m_fs.GetGUID();
	json["fsDisplayName"] = m_fsDisplayName;

	json["lifetimeRange"] = { m_lifetimeRange.min, m_lifetimeRange.max };
	json["speedRange"] = { m_speedRange.min, m_speedRange.max };
	json["sizeRange"] = { m_sizeRange.min, m_sizeRange.max };
	json["aspectRange"] = { m_aspectRange.min, m_aspectRange.max };
	json["rotationRange"] = { m_rotationRange.min, m_rotationRange.max };
	json["angularVelocityRange"] = { m_angularVelocityRange.min, m_angularVelocityRange.max };
	json["startColorRange"] = {
		{ m_startColorRange.min.r, m_startColorRange.min.g, m_startColorRange.min.b, m_startColorRange.min.a },
		{ m_startColorRange.max.r, m_startColorRange.max.g, m_startColorRange.max.b, m_startColorRange.max.a }
	};

	json["bursts"] = nlohmann::json::array();
	for (const Burst &burst : m_bursts)
		json["bursts"].push_back({ { "time", burst.time }, { "count", burst.count } });

	SerializeCurve(json, "sizeOverLifetime", m_sizeOverLifetime);
	SerializeCurve(json, "velocityOverLifetime", m_velocityOverLifetime);
	SerializeCurve(json, "rotationOverLifetime", m_rotationOverLifetime);

	json["randomSeed"] = m_randomSeed;
	json["randomSeedEachPlay"] = m_randomSeedEachPlay;
	json["directionMode"] = static_cast<int>(m_directionMode);
	json["direction"] = { m_direction.x, m_direction.y, m_direction.z };
	json["directionSpread"] = m_directionSpread;
	json["targetPoint"] = { m_targetPoint.x, m_targetPoint.y, m_targetPoint.z };
	json["acceleration"] = { m_acceleration.x, m_acceleration.y, m_acceleration.z };
	json["turbulenceStrength"] = m_turbulenceStrength;
	json["turbulenceFrequency"] = m_turbulenceFrequency;

	json["colorOverLifetime"] = nlohmann::json::array();
	for (const ColorStop &stop : m_colorOverLifetime)
		json["colorOverLifetime"].push_back({ { "time", stop.time }, { "color", { stop.color.r, stop.color.g, stop.color.b, stop.color.a } } });

	json["orbitPoints"] = nlohmann::json::array();
	for (const OrbitPoint &orbit : m_orbitPoints)
		json["orbitPoints"].push_back({
			{ "position", { orbit.position.x, orbit.position.y, orbit.position.z } },
			{ "axis", { orbit.axis.x, orbit.axis.y, orbit.axis.z } },
			{ "radius", orbit.radius },
			{ "angularSpeed", orbit.angularSpeed },
			{ "strength", orbit.strength },
			{ "gravityOnly", orbit.gravityOnly },
			{ "softening", orbit.softening } });
	return json;
}

void ParticleEmitterComponent::DeserializeImpl(const nlohmann::json p_compJson)
{
	if (p_compJson.contains("sortingTarget"))
	{
		SceneObjectID sortingTargetID;
		sortingTargetID.nodeID = p_compJson["sortingTarget"].get<uint64_t>();
		m_sortingTargetRef.SetSerializedID(sortingTargetID);
	}

	if (p_compJson.contains("sortIterations")) m_sortingIterations = p_compJson["sortIterations"].get<int>();

	if (p_compJson.contains("duration")) SetDuration(p_compJson["duration"].get<float>());
	if (p_compJson.contains("looping")) SetLooping(p_compJson["looping"].get<bool>());
	if (p_compJson.contains("clearOnStop")) SetClearOnStop(p_compJson["clearOnStop"].get<bool>());
	if (p_compJson.contains("playOnAwake")) SetPlayOnAwake(p_compJson["playOnAwake"].get<bool>());
	if (p_compJson.contains("pauseIfUnseen")) SetPauseIfUnseen(p_compJson["pauseIfUnseen"].get<bool>());
	if (p_compJson.contains("minBoundsExtents"))
	{
		const auto &v = p_compJson["minBoundsExtents"];
		m_minBoundsExtents = glm::vec3(v[0].get<float>(), v[1].get<float>(), v[2].get<float>());
	}
	if (p_compJson.contains("minBoundsOffset"))
	{
		const auto &v = p_compJson["minBoundsOffset"];
		m_minBoundsOffset = glm::vec3(v[0].get<float>(), v[1].get<float>(), v[2].get<float>());
	}
	if (p_compJson.contains("startDelay")) SetStartDelay(p_compJson["startDelay"].get<float>());
	if (p_compJson.contains("timeScale")) SetTimeScale(p_compJson["timeScale"].get<float>());
	if (p_compJson.contains("updateRate")) SetUpdateRate(p_compJson["updateRate"].get<float>());
	if (p_compJson.contains("collisionRaycastEnabled")) SetCollisionRaycastEnabled(p_compJson["collisionRaycastEnabled"].get<bool>());
	if (p_compJson.contains("collisionRaycastFrequency")) SetCollisionRaycastFrequency(p_compJson["collisionRaycastFrequency"].get<float>());
	if (p_compJson.contains("collisionLayerMask")) SetCollisionLayerMask(static_cast<CollisionLayer>(p_compJson["collisionLayerMask"].get<uint16_t>()));
	if (p_compJson.contains("maxParticles")) SetMaxParticles(p_compJson["maxParticles"].get<uint32_t>());
	if (p_compJson.contains("emissionRate")) SetEmissionRate(p_compJson["emissionRate"].get<float>());
	if (p_compJson.contains("emissionRateOverDistance")) SetEmissionRateOverDistance(p_compJson["emissionRateOverDistance"].get<float>());
	if (p_compJson.contains("emissionRateRange"))
	{
		const auto &v = p_compJson["emissionRateRange"];
		SetEmissionRateRange({ v[0].get<float>(), v[1].get<float>() });
	}
	if (p_compJson.contains("randomizeEmissionRate")) SetRandomizeEmissionRate(p_compJson["randomizeEmissionRate"].get<bool>());
	if (p_compJson.contains("inheritVelocity")) SetInheritVelocity(p_compJson["inheritVelocity"].get<float>());
	if (p_compJson.contains("gravityModifier")) SetGravityModifier(p_compJson["gravityModifier"].get<float>());
	if (p_compJson.contains("emissionShape")) SetEmissionShape(static_cast<EmissionShape>(p_compJson["emissionShape"].get<int>()));
	if (p_compJson.contains("simulationSpace")) SetSimulationSpace(static_cast<SimulationSpace>(p_compJson["simulationSpace"].get<int>()));
	if (p_compJson.contains("startColorMode")) SetStartColorMode(static_cast<StartColorMode>(p_compJson["startColorMode"].get<int>()));
	if (p_compJson.contains("shapeRadius")) SetShapeRadius(p_compJson["shapeRadius"].get<float>());
	if (p_compJson.contains("shapeBoxSize"))
	{
		const auto &v = p_compJson["shapeBoxSize"];
		SetShapeBoxSize(glm::vec3(v[0].get<float>(), v[1].get<float>(), v[2].get<float>()));
	}
	if (p_compJson.contains("coneAngle")) SetConeAngle(p_compJson["coneAngle"].get<float>());
	if (p_compJson.contains("transparent")) m_transparent = p_compJson["transparent"].get<bool>();
	if (p_compJson.contains("gpuSimulation")) SetGpuSimulation(p_compJson["gpuSimulation"].get<bool>());
	if (p_compJson.contains("workerThreadUpdates")) SetWorkerThreadUpdates(p_compJson["workerThreadUpdates"].get<bool>());
	if (p_compJson.contains("billboardOffset"))
	{
		const auto &v = p_compJson["billboardOffset"];
		SetBillboardOffset(glm::vec2(v[0].get<float>(), v[1].get<float>()));
	}
	if (p_compJson.contains("textureGUID")) SetTextureGUID(p_compJson["textureGUID"].get<GUID>());
	if (p_compJson.contains("textureDisplayName")) m_textureDisplayName = p_compJson["textureDisplayName"].get<std::string>();
	if (p_compJson.contains("particleSheet")) SetParticleSheet(p_compJson["particleSheet"].get<bool>());
	if (p_compJson.contains("sheetColumns")) SetSheetColumns(p_compJson["sheetColumns"].get<uint32_t>());
	if (p_compJson.contains("sheetRows")) SetSheetRows(p_compJson["sheetRows"].get<uint32_t>());
	if (p_compJson.contains("tileSelection")) SetTileSelection(static_cast<TileSelection>(p_compJson["tileSelection"].get<int>()));
	if (p_compJson.contains("tileIndex")) SetTileIndex(p_compJson["tileIndex"].get<uint32_t>());
	if (p_compJson.contains("tileRange"))
	{
		const auto &v = p_compJson["tileRange"];
		SetTileRange({ v[0].get<uint32_t>(), v[1].get<uint32_t>() });
	}
	if (p_compJson.contains("vsGUID")) SetVSGUID(p_compJson["vsGUID"].get<GUID>());
	if (p_compJson.contains("vsDisplayName")) m_vsDisplayName = p_compJson["vsDisplayName"].get<std::string>();
	if (p_compJson.contains("gsGUID")) SetGSGUID(p_compJson["gsGUID"].get<GUID>());
	if (p_compJson.contains("gsDisplayName")) m_gsDisplayName = p_compJson["gsDisplayName"].get<std::string>();
	if (p_compJson.contains("fsGUID")) SetFSGUID(p_compJson["fsGUID"].get<GUID>());
	if (p_compJson.contains("fsDisplayName")) m_fsDisplayName = p_compJson["fsDisplayName"].get<std::string>();

	if (p_compJson.contains("lifetimeRange"))
	{
		const auto &v = p_compJson["lifetimeRange"];
		SetLifetimeRange({ v[0].get<float>(), v[1].get<float>() });
	}
	if (p_compJson.contains("speedRange"))
	{
		const auto &v = p_compJson["speedRange"];
		SetSpeedRange({ v[0].get<float>(), v[1].get<float>() });
	}
	if (p_compJson.contains("sizeRange"))
	{
		const auto &v = p_compJson["sizeRange"];
		SetSizeRange({ v[0].get<float>(), v[1].get<float>() });
	}
	if (p_compJson.contains("aspectRange"))
	{
		const auto &v = p_compJson["aspectRange"];
		SetAspectRange({ v[0].get<float>(), v[1].get<float>() });
	}
	if (p_compJson.contains("rotationRange"))
	{
		const auto &v = p_compJson["rotationRange"];
		SetRotationRange({ v[0].get<float>(), v[1].get<float>() });
	}
	if (p_compJson.contains("angularVelocityRange"))
	{
		const auto &v = p_compJson["angularVelocityRange"];
		SetAngularVelocityRange({ v[0].get<float>(), v[1].get<float>() });
	}
	if (p_compJson.contains("startColorRange"))
	{
		const auto &v = p_compJson["startColorRange"];
		m_startColorRange = {
			glm::vec4(v[0][0].get<float>(), v[0][1].get<float>(), v[0][2].get<float>(), v[0][3].get<float>()),
			glm::vec4(v[1][0].get<float>(), v[1][1].get<float>(), v[1][2].get<float>(), v[1][3].get<float>())
		};
	}

	if (p_compJson.contains("bursts"))
	{
		ClearBursts();
		for (const nlohmann::json &burst : p_compJson["bursts"])
			AddBurst(burst["time"].get<float>(), burst["count"].get<uint32_t>());
	}

	DeserializeCurve(p_compJson, "sizeOverLifetime", m_sizeOverLifetime);
	DeserializeCurve(p_compJson, "velocityOverLifetime", m_velocityOverLifetime);
	DeserializeCurve(p_compJson, "rotationOverLifetime", m_rotationOverLifetime);

	if (p_compJson.contains("randomSeed")) SetRandomSeed(p_compJson["randomSeed"].get<uint32_t>());
	if (p_compJson.contains("randomSeedEachPlay")) SetRandomSeedEachPlay(p_compJson["randomSeedEachPlay"].get<bool>());
	if (p_compJson.contains("directionMode")) m_directionMode = static_cast<DirectionMode>(p_compJson["directionMode"].get<int>());
	if (p_compJson.contains("direction"))
	{
		const auto &v = p_compJson["direction"];
		m_direction = glm::vec3(v[0].get<float>(), v[1].get<float>(), v[2].get<float>());
	}
	if (p_compJson.contains("directionSpread")) SetDirectionSpread(p_compJson["directionSpread"].get<float>());
	if (p_compJson.contains("targetPoint"))
	{
		const auto &v = p_compJson["targetPoint"];
		SetTargetPoint(glm::vec3(v[0].get<float>(), v[1].get<float>(), v[2].get<float>()));
	}
	if (p_compJson.contains("acceleration"))
	{
		const auto &v = p_compJson["acceleration"];
		m_acceleration = glm::vec3(v[0].get<float>(), v[1].get<float>(), v[2].get<float>());
	}
	if (p_compJson.contains("turbulenceStrength")) SetTurbulenceStrength(p_compJson["turbulenceStrength"].get<float>());
	if (p_compJson.contains("turbulenceFrequency")) SetTurbulenceFrequency(p_compJson["turbulenceFrequency"].get<float>());

	if (p_compJson.contains("colorOverLifetime"))
	{
		std::vector<ColorStop> stops;
		for (const nlohmann::json &stop : p_compJson["colorOverLifetime"])
		{
			const auto &c = stop["color"];
			stops.push_back({ stop["time"].get<float>(), glm::vec4(c[0].get<float>(), c[1].get<float>(), c[2].get<float>(), c[3].get<float>()) });
		}
		SetColorOverLifetime(std::move(stops));
	}

	if (p_compJson.contains("orbitPoints"))
	{
		ClearOrbitPoints();
		for (const nlohmann::json &orbit : p_compJson["orbitPoints"])
		{
			const auto &p = orbit["position"];
			const auto &a = orbit["axis"];
			OrbitPoint point;
			point.position = glm::vec3(p[0].get<float>(), p[1].get<float>(), p[2].get<float>());
			point.axis = glm::vec3(a[0].get<float>(), a[1].get<float>(), a[2].get<float>());
			point.radius = orbit["radius"].get<float>();
			point.angularSpeed = orbit["angularSpeed"].get<float>();
			point.strength = orbit["strength"].get<float>();
			point.gravityOnly = orbit.value("gravityOnly", false);
			point.softening = orbit.value("softening", 0.5f);
			AddOrbitPoint(point);
		}
	}
}

void ParticleEmitterComponent::ResolveReferences(SerializationContext &p_context)
{
	auto sortingTarget = p_context.FindNode(m_sortingTargetRef.serializedID.nodeID);
	if (sortingTarget)
	{
		m_sortingTargetRef.SetTarget(sortingTarget);
	}
}

void ParticleEmitterComponent::RenderUIImpl()
{
#ifdef _EDITOR
	using namespace ImGui;

	m_uiSelected = true;

	PushID(this);
	PushItemWidth(GetFontSize() * 12.0f);

	auto ResetOnRightClick = [](int lineNumber, auto &&reset) {
		std::string popupID = "ResetPopup" + std::to_string(lineNumber);
		if (ImGui::BeginPopupContextItem(popupID.c_str()))
		{
			if (ImGui::MenuItem("Reset"))
				reset();
			ImGui::EndPopup();
		}
	};

	int iter = 0;
	auto RenderRange = [&ResetOnRightClick, &iter](const char *label, const char *tooltip, FloatRange &range, float speed, float minLimit, float maxLimit, FloatRange defaults) {
		float values[2] = { range.min, range.max };
		if (ImGui::DragFloat2(label, values, speed, minLimit, maxLimit))
		{
			// Only the component that changed may move, and it must not cross the other one
			if (values[0] != range.min)
				values[0] = std::min(values[0], values[1]);
			else
				values[1] = std::max(values[1], values[0]);
			range.min = values[0];
			range.max = values[1];
		}
		ImGui::SetItemTooltip("%s", tooltip);
		ResetOnRightClick(__LINE__ + (iter++) * 1000, [&] { range = defaults; });
	};

	auto RenderCurve = [&ResetOnRightClick](const char *label, const char *tooltip, ScalarCurve &curve) {
		BeginChild(label, ImVec2(ImGui::GetContentRegionAvail().x, 0), ImGuiChildFlags_AutoResizeX | ImGuiChildFlags_AutoResizeY);

		std::vector<ImGui::BezierPoint> points;
		points.reserve(curve.points.size());
		for (const auto &point : curve.points)
		{
			points.push_back({
				ImVec2(point.position.x, point.position.y),
				ImVec2(point.controlPoint1.x, point.controlPoint1.y),
				ImVec2(point.controlPoint2.x, point.controlPoint2.y)
			});
		}

		ImGuiStorage *storage = ImGui::GetStateStorage();

		const char *curveTypeNames[] = { "Linear", "Quadratic Bezier", "Cubic Bezier" };
		int curveType = static_cast<int>(curve.type);

		ImGuiID heightID = ImGui::GetID("height");
		ImGuiID minValueID = ImGui::GetID("minValue");
		ImGuiID maxValueID = ImGui::GetID("maxValue");
		ImGuiID lineThicknessID = ImGui::GetID("lineThickness");

		int height = storage->GetInt(heightID, 150);
		float minValue = storage->GetFloat(minValueID, 0.0f);
		float maxValue = storage->GetFloat(maxValueID, 2.0f);
		float lineThickness = storage->GetFloat(lineThicknessID, 3.0f);

		ImGuiCurveEditFlags flags = ImGuiCurveEditFlags_ClampPoints | ImGuiCurveEditFlags_ForceSpanWidth | ImGuiCurveEditFlags_ForceInjective;
		if (curve.type == Curves::CurveType::BezierQuadratic)    flags |= ImGuiCurveEditFlags_Quadratic;
		else if (curve.type == Curves::CurveType::Linear)        flags |= ImGuiCurveEditFlags_Linear;

		if (ImGui::CurveEdit(label, &points, ImVec2(0, height), ImRect(0.0f, minValue, 1.0f, maxValue), lineThickness,
			ImRect(48, 24, 20, 24), ImVec2i(4, 4), flags))
		{
			curve.points.clear();
			for (const ImGui::BezierPoint &point : points)
			{
				Curves::Point<glm::vec2> value;
				value.position = glm::vec2(point.position.x, point.position.y);
				value.controlPoint1 = glm::vec2(point.controlPoint1.x, point.controlPoint1.y);
				value.controlPoint2 = glm::vec2(point.controlPoint2.x, point.controlPoint2.y);
				curve.points.push_back(value);
			}
		}
		else if (ImGui::BeginPopupContextItem("Curve Options"))
		{
			if (ImGui::Button("Reset"))
				curve = MakeDefaultCurve(1.0f);

			if (ImGui::Combo("Curve Type", &curveType, curveTypeNames, IM_ARRAYSIZE(curveTypeNames)))
				curve.type = static_cast<Curves::CurveType>(curveType);
			ResetOnRightClick(__LINE__, [&] { curve.type = Curves::CurveType::Linear; });

			if (ImGui::DragInt("Height", &height, 0.5f, 1))
				storage->SetInt(heightID, height);
			ResetOnRightClick(__LINE__, [&] { storage->SetInt(heightID, 150); });

			if (ImGui::DragFloat("Min Value", &minValue, 0.005f))
			{
				minValue = std::min(minValue, maxValue);
				storage->SetFloat(minValueID, minValue);
			}
			ResetOnRightClick(__LINE__, [&] { storage->SetFloat(minValueID, 0.0f); });

			if (ImGui::DragFloat("Max Value", &maxValue, 0.005f))
			{
				maxValue = std::max(maxValue, minValue);
				storage->SetFloat(maxValueID, maxValue);
			}
			ResetOnRightClick(__LINE__, [&] { storage->SetFloat(maxValueID, 2.0f); });

			if (ImGui::DragFloat("Line Thickness", &lineThickness, 0.05f, 1))
				storage->SetFloat(lineThicknessID, lineThickness);
			ResetOnRightClick(__LINE__, [&] { storage->SetFloat(lineThicknessID, 3.0f); });

			ImGui::EndPopup();
		}

		EndChild();
		SetItemTooltip("%s", tooltip);
	};

	auto RenderGradientEditor = [](const char *label, std::vector<ColorStop> &stops) {
		ImGuiStorage *storage = ImGui::GetStateStorage();
		const ImGuiID selectedID = ImGui::GetID("selectedColorStop");
		int selected = storage->GetInt(selectedID, -1);
		if (selected >= static_cast<int>(stops.size()))
			selected = -1;

		const float barWidth = std::max(1.0f, GetContentRegionAvail().x);
		const float barHeight = 24.0f;
		const float handleRow = 14.0f;
		const ImVec2 origin = GetCursorScreenPos();
		const auto timeToX = [&](float t) { return origin.x + barWidth * t; };
		const float mouseT = std::clamp((GetMousePos().x - origin.x) / barWidth, 0.0f, 1.0f);

		ImDrawList *drawList = GetWindowDrawList();
		constexpr int segments = 64;
		for (int i = 0; i < segments; ++i)
		{
			const float t0 = static_cast<float>(i) / segments;
			const float t1 = static_cast<float>(i + 1) / segments;
			const glm::vec4 c = EvaluateGradient(stops, (t0 + t1) * 0.5f);
			drawList->AddRectFilled(
				ImVec2(timeToX(t0), origin.y),
				ImVec2(timeToX(t1), origin.y + barHeight),
				ColorConvertFloat4ToU32(ImVec4(c.r, c.g, c.b, c.a)));
		}
		drawList->AddRect(origin, ImVec2(origin.x + barWidth, origin.y + barHeight), IM_COL32(255, 255, 255, 60));

		std::string barLabel = std::string(label) + "##GradientBar";
		InvisibleButton(barLabel.c_str(), ImVec2(barWidth, barHeight));
		SetItemTooltip("Colour across the particle's lifetime, from birth (left) to death (right).\n" 
						"Drag handles to move them. Double-click the bar to add a stop.");
		const bool hoveredBar = IsItemHovered();

		std::string handleLabel = std::string(label) + "##GradientHandleRow";
		InvisibleButton(handleLabel.c_str(), ImVec2(barWidth, handleRow), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
		const bool hoveredHandleRow = IsItemHovered();
		const bool activeHandleRow = IsItemActive();

		if (IsItemActivated())
		{
			selected = -1;
			float bestDistance = 8.0f;
			for (int i = 0; i < static_cast<int>(stops.size()); ++i)
			{
				const float distance = std::abs(GetMousePos().x - timeToX(stops[i].time));
				if (distance < bestDistance)
				{
					bestDistance = distance;
					selected = i;
				}
			}
		}

		if (hoveredBar && IsMouseDoubleClicked(ImGuiMouseButton_Left))
		{
			stops.push_back({ mouseT, EvaluateGradient(stops, mouseT) });
			SortColorStops(stops);
			selected = -1;
		}

		// Double-clicking a handle deletes it, unless it's the only handle left
		if (hoveredHandleRow && IsMouseDoubleClicked(ImGuiMouseButton_Left))
		{
			if (selected >= 0 && stops.size() > 1)
			{
				stops.erase(stops.begin() + selected);
				selected = -1;
			}
		}

		// Right-clicking a handle opens a color picker for it
		static int colorPickerPopupID = 0;
		if (hoveredHandleRow && IsMouseClicked(ImGuiMouseButton_Right))
		{
			if (selected >= 0)
			{
				OpenPopup("ColorPickerPopup");
				colorPickerPopupID = selected;
			}
		}

		if (BeginPopup("ColorPickerPopup"))
		{
			if (colorPickerPopupID >= 0)
			{
				ColorEdit4("##Color", &stops[colorPickerPopupID].color.r, ImGuiColorEditFlags_AlphaBar);
				SetItemTooltip("Colour and alpha at this stop.");
			}
			EndPopup();
		}

		if (selected >= 0 && activeHandleRow && IsMouseDragging(ImGuiMouseButton_Left))
			stops[selected].time = mouseT;

		if (selected >= 0 && IsItemDeactivated())
		{
			SortColorStops(stops);
			selected = -1;
		}
		storage->SetInt(selectedID, selected);

		for (int i = 0; i < static_cast<int>(stops.size()); ++i)
		{
			const glm::vec4 &c = stops[i].color;
			const ImVec2 center(timeToX(stops[i].time), origin.y + barHeight + handleRow * 0.5f);
			drawList->AddRectFilled(
				ImVec2(center.x - 5.0f, center.y - 5.0f),
				ImVec2(center.x + 5.0f, center.y + 5.0f),
				ColorConvertFloat4ToU32(ImVec4(c.r, c.g, c.b, 1.0f)));
			drawList->AddRect(
				ImVec2(center.x - 5.0f, center.y - 5.0f),
				ImVec2(center.x + 5.0f, center.y + 5.0f),
				i == selected ? IM_COL32(255, 255, 255, 255) : IM_COL32(25, 25, 25, 255),
				0.0f, 0, i == selected ? 2.0f : 1.0f);
		}
	};

	auto RenderColorStopList = [](std::vector<ColorStop> &stops) {
		std::size_t removeIndex = stops.size();
		bool changed = false;
		for (std::size_t i = 0; i < stops.size(); ++i)
		{
			PushID(static_cast<int>(i));
			float time = stops[i].time;
			if (ImGui::SliderFloat("Time", &time, 0.0f, 1.0f))
			{
				stops[i].time = time;
				changed = true;
			}
			ImGui::SetItemTooltip("Position of this stop along the lifetime, from 0 for birth to 1 for death.");
			ImGui::ColorEdit4("Color", &stops[i].color.r, ImGuiColorEditFlags_AlphaBar);
			ImGui::SetItemTooltip("Colour and alpha at this stop.");
			ImGui::BeginDisabled(stops.size() <= 1);
			if (ImGui::Button("Remove"))
				removeIndex = i;
			ImGui::SetItemTooltip("Remove this colour stop. At least one stop is kept.");
			ImGui::EndDisabled();
			ImGui::Separator();
			PopID();
		}
		if (removeIndex < stops.size())
		{
			stops.erase(stops.begin() + removeIndex);
			changed = true;
		}
		if (ImGui::Button("Add Stop"))
		{
			stops.push_back({ 1.0f, stops.empty() ? glm::vec4(1.0f) : stops.back().color });
			changed = true;
		}
		ImGui::SetItemTooltip("Add a stop at the end of the lifetime.");
		ImGui::SameLine();
		if (ImGui::Button("Reset"))
		{
			stops = { { 0.0f, glm::vec4(1.0f) }, { 1.0f, glm::vec4(1.0f) } };
			changed = true;
		}
		ImGui::SetItemTooltip("Restore the default gradient: white, fully opaque.");
		if (changed)
			SortColorStops(stops);
	};

	bool isPlaying = m_playing;
	if (!EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::InPlayMode))
		isPlaying = m_playInEditor && isPlaying;

	if (Button(isPlaying ? "Pause" : "Play"))
	{
		if (isPlaying)
		{
			Pause();
			m_playInEditor = false;
		}
		else
		{
			Play();
			if (!EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::InPlayMode))
				m_playInEditor = true;
		}
	}
	SetItemTooltip("Start the emitter, or pause it while it is playing.");

	SameLine();
	if (Button("Stop"))
		Stop(true);
	SetItemTooltip("Stop the emitter and clear all particles.");

	SameLine();
	if (Button("Burst"))
		Emit(std::max(1u, m_bursts.empty() ? 30u : m_bursts.front().count));
	SetItemTooltip("Emit one burst of particles immediately.");

	if (CollapsingHeader("General", ImGuiTreeNodeFlags_DefaultOpen))
	{
		Checkbox("Looping", &m_looping);
		SetItemTooltip("Restart the emitter automatically when its duration ends.");
		ResetOnRightClick(__LINE__, [&] { SetLooping(true); });

		Checkbox("Play On Awake", &m_playOnAwake);
		SetItemTooltip("Start emitting as soon as the scene loads.");
		ResetOnRightClick(__LINE__, [&] { SetPlayOnAwake(true); });

		Checkbox("Pause if Unseen", &m_pauseIfUnseen);
		SetItemTooltip("Pause the emitter if it is not visible.");
		ResetOnRightClick(__LINE__, [&] { SetPauseIfUnseen(false); });

		Checkbox("Clear On Stop", &m_clearOnStop);
		SetItemTooltip("Remove all particles when the emitter is stopped.");
		ResetOnRightClick(__LINE__, [&] { SetClearOnStop(false); });

		if (DragFloat("Duration", &m_duration, 0.05f))
			m_duration = std::max(0.0f, m_duration);
		SetItemTooltip("Length of one emission cycle, in seconds. Bursts are timed within it.");
		ResetOnRightClick(__LINE__, [&] { SetDuration(5.0f); });

		DragFloat("Start Delay", &m_startDelay, 0.025f, 0.0f, 60.0f);
		SetItemTooltip("Seconds to wait after playing before the first particle is emitted.");
		ResetOnRightClick(__LINE__, [&] { SetStartDelay(0.0f); });

		float timeScale = m_timeScale;
		if (DragFloat("Time Scale", &timeScale, 0.005f, 0.0f))
			SetTimeScale(timeScale);
		SetItemTooltip("Speed multiplier for the simulation. 0 freezes it, 2 runs at double speed.");
		ResetOnRightClick(__LINE__, [&] { SetTimeScale(1.0f); });

		float updateRate = m_updateRate;
		if (DragFloat("Update Rate (Hz)", &updateRate, 0.25f, 0.0f, 1000.0f))
			SetUpdateRate(updateRate);
		SetItemTooltip("Simulation updates per second, capped to once per frame. 0: every frame.");
		ResetOnRightClick(__LINE__, [&] { SetUpdateRate(0.0f); });

		int maxParticles = static_cast<int>(m_maxParticles);
		if (DragInt("Max Particles", &maxParticles, 0.5f, 1, 1000000))
			SetMaxParticles(static_cast<uint32_t>(maxParticles));
		SetItemTooltip("Maximum number of particles alive at once.");
		ResetOnRightClick(__LINE__, [&] { SetMaxParticles(1000u); });

		int seed = static_cast<int>(m_randomSeed & 0x7FFFFFFFu);
		if (DragInt("Random Seed", &seed, 0.5f, 0, 0x7FFFFFFF))
			SetRandomSeed(static_cast<uint32_t>(seed));
		SetItemTooltip("Seed for all random values. The same seed gives the same result.");
		ResetOnRightClick(__LINE__, [&] { SetRandomSeed(0xD20B1E7u); });

		SameLine();
		if (Button("Reroll"))
			SetRandomSeed(static_cast<uint32_t>(m_random()) & 0x7FFFFFFFu);
		SetItemTooltip("Pick a new random seed.");

		Checkbox("Random Seed Each Play", &m_randomSeedEachPlay);
		SetItemTooltip("Use a new random seed every time the emitter plays. Turn off to replay the same result from the seed above.");
		ResetOnRightClick(__LINE__, [&] { SetRandomSeedEachPlay(false); });

		const char *spaceNames[] = { "Local", "World" };
		int space = static_cast<int>(m_simulationSpace);
		if (Combo("Simulation Space", &space, spaceNames, IM_ARRAYSIZE(spaceNames)))
			m_simulationSpace = static_cast<SimulationSpace>(space);
		SetItemTooltip("Local: particles move with the emitter. World: particles stay where they were emitted.");
		ResetOnRightClick(__LINE__, [&] { SetSimulationSpace(SimulationSpace::World); });
	}

	if (CollapsingHeader("Collision"))
	{
		bool collisionRaycastEnabled = m_collisionRaycastEnabled;
		if (Checkbox("Expire On Collision", &collisionRaycastEnabled))
			SetCollisionRaycastEnabled(collisionRaycastEnabled);
		SetItemTooltip("Raycast particle movement and expire particles when they hit a node on the selected collision layers.");
		ResetOnRightClick(__LINE__, [&] { SetCollisionRaycastEnabled(false); });

		BeginDisabled(!m_collisionRaycastEnabled);
		float collisionRaycastFrequency = m_collisionRaycastFrequency;
		if (DragFloat("Raycast Frequency (Hz)", &collisionRaycastFrequency, 0.25f, 0.1f, 1000.0f))
			SetCollisionRaycastFrequency(collisionRaycastFrequency);
		SetItemTooltip("Raycasts per second per particle. Each particle's checks are staggered to spread the work across frames.");
		ResetOnRightClick(__LINE__, [&] { SetCollisionRaycastFrequency(10.0f); });

		CollisionLayer collisionLayerMask = m_collisionLayerMask;
		if (CollisionLayerUtility::SetLayerMaskUI("Collision Layer Mask", collisionLayerMask))
			SetCollisionLayerMask(collisionLayerMask);
		EndDisabled();
	}

	if (CollapsingHeader("Emission"))
	{
		if (Checkbox("Randomize Emission Rate", &m_randomizeEmissionRate))
			RollEmissionRate();
		SetItemTooltip("Roll the emission rate from a range instead of using a fixed value.");
		ResetOnRightClick(__LINE__, [&] { SetRandomizeEmissionRate(false); });
		if (m_randomizeEmissionRate)
		{
			const FloatRange before = m_emissionRateRange;
			RenderRange("Emission Rate", "Range the emission rate is rolled from each time the emitter starts or loops.", m_emissionRateRange, 0.25f, 0.0f, 100000.0f, { 5.0f, 15.0f });
			if (before.min != m_emissionRateRange.min || before.max != m_emissionRateRange.max)
				RollEmissionRate();
			TextDisabled("A new rate is rolled each time the emitter starts or loops.");
		}
		else
		{
			DragFloat("Emission Rate", &m_emissionRate, 0.25f, 0.0f, 100000.0f);
			SetItemTooltip("Particles emitted per second.");
			ResetOnRightClick(__LINE__, [&] { SetEmissionRate(10.0f); });
		}
		DragFloat("Emission Rate Over Distance", &m_emissionRateOverDistance, 0.025f, 0.0f, 100000.0f);
		SetItemTooltip("Extra particles emitted per world unit the emitter travels, on top of the rate.");
		ResetOnRightClick(__LINE__, [&] { SetEmissionRateOverDistance(0.0f); });
		TextDisabled("Particles per world unit the emitter travels.");

		if (TreeNodeEx(("Bursts (" + std::to_string(m_bursts.size()) + ")###Bursts").c_str(), ImGuiTreeNodeFlags_DefaultOpen))
		{
			std::size_t removeIndex = m_bursts.size();
			for (std::size_t i = 0; i < m_bursts.size(); ++i)
			{
				PushID(static_cast<int>(i));
				const std::string label = "Burst " + std::to_string(i + 1);
				if (TreeNodeEx(label.c_str(), ImGuiTreeNodeFlags_DefaultOpen))
				{
					float time = m_bursts[i].time;
					int count = static_cast<int>(m_bursts[i].count);
					if (DragFloat("Time", &time, 0.025f, 0.0f, m_duration))
						m_bursts[i].time = std::max(0.0f, time);
					SetItemTooltip("Time in the emission cycle, in seconds, when this burst fires.");
					ResetOnRightClick(__LINE__, [&] { m_bursts[i].time = 0.0f; });
					if (DragInt("Count", &count, 0.5f, 1, 1000000))
						m_bursts[i].count = static_cast<uint32_t>(std::max(1, count));
					SetItemTooltip("Number of particles emitted by this burst.");
					ResetOnRightClick(__LINE__, [&] { m_bursts[i].count = 30u; });
					if (Button("Remove"))
						removeIndex = i;
					SetItemTooltip("Remove this burst.");
					TreePop();
				}
				PopID();
			}
			if (removeIndex < m_bursts.size())
				m_bursts.erase(m_bursts.begin() + removeIndex);
			if (Button("Add Burst"))
				AddBurst(0.0f, 30);
			SetItemTooltip("Add a burst at time 0 with 30 particles.");
			TreePop();
		}
	}

	if (CollapsingHeader("Start Values"))
	{
		RenderRange("Lifetime", "Range particle lifetimes are picked from, in seconds.", m_lifetimeRange, 0.025f, 0.001f, 3600.0f, { 1.0f, 2.0f });
		RenderRange("Speed", "Range initial particle speeds are picked from, in units per second.", m_speedRange, 0.025f, -1000.0f, 1000.0f, { 5.0f, 5.0f });
		if (m_simulationSpace == SimulationSpace::World)
		{
			float inheritVelocity = m_inheritVelocity;
			if (DragFloat("Inherit Velocity", &inheritVelocity, 0.005f, 0.0f, 100.0f))
				SetInheritVelocity(inheritVelocity);
			SetItemTooltip("Fraction of the emitter's velocity that new particles inherit. World space only.");
			ResetOnRightClick(__LINE__, [&] { SetInheritVelocity(0.0f); });
		}
		else
		{
			TextDisabled("Inherit Velocity requires World simulation space.");
		}
		RenderRange("Size", "Range particle sizes are picked from, in world units.", m_sizeRange, 0.005f, 0.0f, 1000.0f, { 0.1f, 0.1f });
		RenderRange("Aspect", "Range particle aspect ratios are picked from.", m_aspectRange, 0.005f, 0.0f, 1000.0f, { 1.0f, 1.0f });
		RenderRange("Rotation", "Range initial particle rotations are picked from, in degrees.", m_rotationRange, 0.5f, -3600.0f, 3600.0f, { 0.0f, 0.0f });
		RenderRange("Angular Velocity", "Range particle spin speeds are picked from, in degrees per second.", m_angularVelocityRange, 0.5f, -3600.0f, 3600.0f, { 0.0f, 0.0f });
		ColorEdit4("Start Color Min", &m_startColorRange.min.r);
		SetItemTooltip("Lower colour bound. Each particle's starting colour is picked between Min and Max.");
		ResetOnRightClick(__LINE__, [&] { m_startColorRange.min = glm::vec4(1.0f); });
		ColorEdit4("Start Color Max", &m_startColorRange.max.r);
		SetItemTooltip("Upper colour bound. Each particle's starting colour is picked between Min and Max.");
		ResetOnRightClick(__LINE__, [&] { m_startColorRange.max = glm::vec4(1.0f); });
		const char *startColorModeNames[] = { "Random Per Component", "Lerp", "Spherical Lerp" };
		int startColorMode = static_cast<int>(m_startColorMode);
		if (Combo("Start Color Mode", &startColorMode, startColorModeNames, IM_ARRAYSIZE(startColorModeNames)))
			m_startColorMode = static_cast<StartColorMode>(startColorMode);
		SetItemTooltip("How colours are picked between Min and Max. Random Per Component picks each channel independently; Lerp blends linearly; Spherical Lerp blends along the colour direction.");
		ResetOnRightClick(__LINE__, [&] { SetStartColorMode(StartColorMode::Lerp); });
	}

	if (CollapsingHeader("Shape"))
	{
		const char *shapeNames[] = { "Point", "Sphere", "Hemisphere", "Box", "Cone", "Circle", "SphereShell", "HemisphereShell", "CircleShell" };
		int shape = static_cast<int>(m_emissionShape);
		if (Combo("Emission Shape", &shape, shapeNames, IM_ARRAYSIZE(shapeNames)))
			SetEmissionShape(static_cast<EmissionShape>(shape));
		SetItemTooltip("Region particles spawn in. The Shape direction mode uses its directions.");
		ResetOnRightClick(__LINE__, [&] { SetEmissionShape(EmissionShape::Point); });

		if (m_emissionShape == EmissionShape::Sphere ||  m_emissionShape == EmissionShape::SphereShell || 
			m_emissionShape == EmissionShape::Hemisphere || m_emissionShape == EmissionShape::HemisphereShell || 
			m_emissionShape == EmissionShape::Cone || 
			m_emissionShape == EmissionShape::Circle || m_emissionShape == EmissionShape::CircleShell)
		{
			float radius = m_shapeRadius;
			if (DragFloat("Radius", &radius, 0.025f, 0.0f, 1000.0f))
				SetShapeRadius(radius);
			SetItemTooltip("Radius of the shape, in world units.");
			ResetOnRightClick(__LINE__, [&] { SetShapeRadius(1.0f); });
		}

		if (m_emissionShape == EmissionShape::Box)
		{
			glm::vec3 boxSize = m_shapeBoxSize;
			if (DragFloat3("Box Size", &boxSize.x, 0.025f, 0.0f, 1000.0f))
				SetShapeBoxSize(boxSize);
			SetItemTooltip("Full width, height and depth of the box, in world units.");
			ResetOnRightClick(__LINE__, [&] { SetShapeBoxSize(glm::vec3(1.0f)); });
		}

		if (m_emissionShape == EmissionShape::Cone)
		{
			float angle = m_coneAngle;
			if (DragFloat("Cone Angle", &angle, 0.25f, 0.0f, 180.0f))
				SetConeAngle(angle);
			SetItemTooltip("Half-angle of the cone, in degrees, measured from its axis to its edge.");
			ResetOnRightClick(__LINE__, [&] { SetConeAngle(25.0f); });
		}
	}

	if (CollapsingHeader("Direction"))
	{
		const char *directionNames[] = { "Shape", "Fixed", "Towards Point", "Random Point In Shape", "Random" };
		int directionMode = static_cast<int>(m_directionMode);
		if (Combo("Direction Mode", &directionMode, directionNames, IM_ARRAYSIZE(directionNames)))
			SetDirectionMode(static_cast<DirectionMode>(directionMode));
		SetItemTooltip("Shape: use the shape's own directions. Fixed: one direction with spread. Towards Point: aim at a point. Random Point In Shape: aim each particle at a random point inside the shape.");
		ResetOnRightClick(__LINE__, [&] { SetDirectionMode(DirectionMode::Shape); });

		if (m_directionMode == DirectionMode::Fixed)
		{
			glm::vec3 direction = m_direction;
			if (DragFloat3("Direction", &direction.x, 0.005f))
				SetDirection(direction);
			SetItemTooltip("Base travel direction, in emitter-local space.");
			ResetOnRightClick(__LINE__, [&] { SetDirection(glm::vec3(0.0f, 1.0f, 0.0f)); });
			float spread = m_directionSpread;
			if (DragFloat("Spread", &spread, 0.25f, 0.0f, 180.0f))
				SetDirectionSpread(spread);
			SetItemTooltip("Random angle, in degrees, that particles may deviate from the base direction.");
			ResetOnRightClick(__LINE__, [&] { SetDirectionSpread(0.0f); });
		}
		else if (m_directionMode == DirectionMode::TowardsPoint)
		{
			glm::vec3 target = m_targetPoint;
			if (DragFloat3("Target Point", &target.x, 0.025f))
				SetTargetPoint(target);
			SetItemTooltip("Point, in emitter-local space, that particles are aimed at.");
			ResetOnRightClick(__LINE__, [&] { SetTargetPoint(glm::vec3(0.0f, 5.0f, 0.0f)); });
			TextDisabled("Particles are aimed at this point in emitter-local space.");
		}
		else if (m_directionMode == DirectionMode::RandomPointInShape)
		{
			TextDisabled("Each particle is aimed at a random point inside the emission shape.");
		}
		else if (m_directionMode == DirectionMode::Random)
		{
			TextDisabled("Each particle is given a random direction.");
		}
		else
		{
			TextDisabled("Particles use the emission shape's own directions.");
		}
	}

	if (CollapsingHeader("Forces"))
	{
		DragFloat("Gravity Modifier", &m_gravityModifier, 0.025f, -10.0f, 10.0f);
		SetItemTooltip("Scales gravity. 0 disables it, negative values pull particles upward.");
		ResetOnRightClick(__LINE__, [&] { SetGravityModifier(0.0f); });

		glm::vec3 acceleration = m_acceleration;
		if (DragFloat3("Acceleration", &acceleration.x, 0.025f, -100.0f, 100.0f))
			SetAcceleration(acceleration);
		SetItemTooltip("Constant acceleration added to every particle's velocity each second.");
		ResetOnRightClick(__LINE__, [&] { SetAcceleration(glm::vec3(0.0f)); });

		float turbulenceStrength = m_turbulenceStrength;
		if (DragFloat("Turbulence Strength", &turbulenceStrength, 0.025f, 0.0f, 100.0f))
			SetTurbulenceStrength(turbulenceStrength);
		SetItemTooltip("Strength of a noise-based force that pushes particles around.");
		ResetOnRightClick(__LINE__, [&] { SetTurbulenceStrength(0.0f); });
		float turbulenceFrequency = m_turbulenceFrequency;
		if (DragFloat("Turbulence Frequency", &turbulenceFrequency, 0.025f, 0.0f, 100.0f))
			SetTurbulenceFrequency(turbulenceFrequency);
		SetItemTooltip("How quickly the turbulence changes across space and time.");
		ResetOnRightClick(__LINE__, [&] { SetTurbulenceFrequency(1.0f); });
	}

	if (CollapsingHeader("Orbit Points"))
	{
		TextDisabled("Orbit points form a ring around their axis. Gravity Only points attract particles instead.");
		std::size_t removeIndex = m_orbitPoints.size();
		for (std::size_t i = 0; i < m_orbitPoints.size(); ++i)
		{
			PushID(static_cast<int>(i));
			const std::string label = "Orbit " + std::to_string(i + 1);
			if (TreeNodeEx(label.c_str(), ImGuiTreeNodeFlags_DefaultOpen))
			{
				OrbitPoint &orbit = m_orbitPoints[i];
				DragFloat3("Position", &orbit.position.x, 0.025f);
				SetItemTooltip("Centre of the orbit point, in emitter-local space.");
				ResetOnRightClick(__LINE__, [&] { orbit.position = glm::vec3(0.0f); });
				Checkbox("Gravity Only", &orbit.gravityOnly);
				SetItemTooltip("Attract particles like a gravity well instead of orbiting them in a ring.");
				ResetOnRightClick(__LINE__, [&] { orbit.gravityOnly = false; });
				if (orbit.gravityOnly)
				{
					DragFloat("Softening", &orbit.softening, 0.005f, 0.01f, 1000.0f);
					SetItemTooltip("Softens the pull near the centre. Higher values give a gentler pull.");
					ResetOnRightClick(__LINE__, [&] { orbit.softening = 0.5f; });
				}
				else
				{
					DragFloat3("Axis", &orbit.axis.x, 0.005f, -1.0f, 1.0f);
					SetItemTooltip("Rotation axis of the orbit ring.");
					ResetOnRightClick(__LINE__, [&] { orbit.axis = glm::vec3(0.0f, 1.0f, 0.0f); });
					DragFloat("Radius", &orbit.radius, 0.025f, 0.0f, 1000.0f);
					SetItemTooltip("Radius of the orbit ring, in world units.");
					ResetOnRightClick(__LINE__, [&] { orbit.radius = 1.0f; });
					DragFloat("Angular Speed", &orbit.angularSpeed, 0.025f, -100.0f, 100.0f);
					SetItemTooltip("How fast particles circle the ring. Negative values reverse the direction.");
					ResetOnRightClick(__LINE__, [&] { orbit.angularSpeed = 1.0f; });
				}
				DragFloat("Strength", &orbit.strength, 0.05f, 0.0f, 100.0f);
				SetItemTooltip("How strongly particles are pulled toward the orbit or gravity well.");
				ResetOnRightClick(__LINE__, [&] { orbit.strength = 5.0f; });
				if (Button("Remove"))
					removeIndex = i;
				SetItemTooltip("Remove this orbit point.");
				TreePop();
			}
			PopID();
		}
		if (removeIndex < m_orbitPoints.size())
			m_orbitPoints.erase(m_orbitPoints.begin() + removeIndex);
		if (Button("Add Orbit Point"))
			AddOrbitPoint({});
		SetItemTooltip("Add an orbit point at the emitter origin.");
	}

	if (CollapsingHeader("Over Lifetime"))
	{
		if (TreeNodeEx("Size"))
		{
			RenderCurve("##Size Over Lifetime", "Multiplier for particle size, from birth (left) to death (right).", m_sizeOverLifetime);
			TreePop();
		}

		if (TreeNodeEx("Velocity"))
		{
			RenderCurve("##Velocity Over Lifetime", "Multiplier for particle velocity, from birth (left) to death (right).", m_velocityOverLifetime);
			TreePop();
		}

		if (TreeNodeEx("Rotation"))
		{
			RenderCurve("##Rotation Over Lifetime", "Extra spin added to each particle, from birth (left) to death (right).", m_rotationOverLifetime);
			TreePop();
		}

		if (TreeNodeEx("Color"))
		{
			RenderGradientEditor("##Color Gradient", m_colorOverLifetime);

			if (TreeNodeEx(("Color Stops (" + std::to_string(m_colorOverLifetime.size()) + ")###ColorStops").c_str(), ImGuiTreeNodeFlags_DefaultOpen))
			{
				RenderColorStopList(m_colorOverLifetime);
				TreePop();
			}

			TreePop();
		}

		// TODO: Emission rate over lifetime
	}

	if (CollapsingHeader("Rendering"))
	{
		Checkbox("Transparent", &m_transparent);
		SetItemTooltip("Render with alpha blending so semi-transparent particles blend with what is behind them.");
		ResetOnRightClick(__LINE__, [&] { m_transparent = true; });

		bool gpuSimulation = m_gpuSimulation;
		if (Checkbox("GPU Acceleration", &gpuSimulation))
			SetGpuSimulation(gpuSimulation);
		SetItemTooltip("Particles are simulated on the GPU instead of the CPU. This is faster for large numbers of particles, but some features are not available.");
		ResetOnRightClick(__LINE__, [&] { m_gpuSimulation = false; });

		Checkbox("Worker Thread Updates", &m_workerThreadUpdates);
		SetItemTooltip("Run CPU particle simulation in the background and apply its results on the next frame. GPU simulation and collision raycasts remain synchronous.");
		ResetOnRightClick(__LINE__, [&] { m_workerThreadUpdates = false; });

		glm::vec2 billboardOffset = m_billboardOffset;
		if (DragFloat2("Billboard Offset", &billboardOffset.x, 0.005f))
			SetBillboardOffset(billboardOffset);
		SetItemTooltip("Moves each billboard in the camera plane, in world units, relative to its particle.");
		ResetOnRightClick(__LINE__, [&] { SetBillboardOffset(glm::vec2(0.0f)); });

		GUID newGUID = C_INVALID_GUID;
		std::string newName;
		if (BeginTable("ParticleTexture", 2, ImGuiTableFlags_SizingStretchProp))
		{
			TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, 120.0f);
			TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);

			if (ResourceSlot("Texture", m_texture.GetGUID(), m_textureDisplayName, newGUID, newName, StaticResourceType::Texture2D))
				SetTextureGUID(newGUID);

			newGUID = C_INVALID_GUID;
			newName.clear();
			if (ResourceSlot("Vertex Shader", m_vs.GetGUID(), m_vsDisplayName, newGUID, newName,
				StaticResourceType::Shader, ShaderResource::ShaderType::Vertex))
				SetVSGUID(newGUID);

			newGUID = C_INVALID_GUID;
			newName.clear();
			if (ResourceSlot("Geometry Shader", m_gs.GetGUID(), m_gsDisplayName, newGUID, newName,
				StaticResourceType::Shader, ShaderResource::ShaderType::Geometry))
				SetGSGUID(newGUID);

			newGUID = C_INVALID_GUID;
			newName.clear();
			if (ResourceSlot("Fragment Shader", m_fs.GetGUID(), m_fsDisplayName, newGUID, newName,
				StaticResourceType::Shader, ShaderResource::ShaderType::Fragment))
				SetFSGUID(newGUID);

			EndTable();
		}

		Checkbox("Particle Sheet", &m_particleSheet);
		SetItemTooltip("The texture is a grid of tiles. Each particle shows one tile instead of the whole texture.");
		ResetOnRightClick(__LINE__, [&] { SetParticleSheet(false); });

		std::weak_ptr<Node> sortingTarget = m_sortingTargetRef.GetTarget();
		if (Editor::NodeSlot("Sorting Target", sortingTarget))
		{
			m_sortingTargetRef.SetTarget(sortingTarget.lock());
		}

		if (!sortingTarget.expired())
		{
			ImGui::DragInt("Sorting Iterations", &m_sortingIterations, 0.25f);
			m_sortingIterations = std::max(0, m_sortingIterations);
		}

		if (m_particleSheet)
		{
			int columns = static_cast<int>(m_sheetColumns);
			if (DragInt("Sheet Columns", &columns, 0.25f, 1, static_cast<int>(MaxSheetDimension)))
				SetSheetColumns(static_cast<uint32_t>(columns));
			SetItemTooltip("Number of tile columns in the texture.");
			ResetOnRightClick(__LINE__, [&] { SetSheetColumns(1); });

			int rows = static_cast<int>(m_sheetRows);
			if (DragInt("Sheet Rows", &rows, 0.25f, 1, static_cast<int>(MaxSheetDimension)))
				SetSheetRows(static_cast<uint32_t>(rows));
			SetItemTooltip("Number of tile rows in the texture.");
			ResetOnRightClick(__LINE__, [&] { SetSheetRows(1); });

			const uint32_t tileCount = m_sheetColumns * m_sheetRows;
			const char *selectionNames[] = { "Fixed", "Random", "Over Lifetime" };
			int selection = static_cast<int>(m_tileSelection);
			if (Combo("Tile Selection", &selection, selectionNames, IM_ARRAYSIZE(selectionNames)))
				SetTileSelection(static_cast<TileSelection>(selection));
			SetItemTooltip("Fixed: every particle shows one tile. Random: each particle picks a tile from the range when it spawns. Over Lifetime: particles play through the range from birth to death.");
			ResetOnRightClick(__LINE__, [&] { SetTileSelection(TileSelection::Fixed); });

			if (m_tileSelection == TileSelection::Fixed)
			{
				int tile = static_cast<int>(m_tileIndex);
				if (DragInt("Tile", &tile, 0.25f, 0, static_cast<int>(tileCount) - 1))
					SetTileIndex(static_cast<uint32_t>(std::max(0, tile)));
				SetItemTooltip("Tile to show, counted from 0 at the top-left, left to right, then top to bottom.");
				ResetOnRightClick(__LINE__, [&] { SetTileIndex(0); });
			}
			else
			{
				int range[2] = { static_cast<int>(m_tileRange.min), static_cast<int>(m_tileRange.max) };
				if (DragInt2("Tile Range", range, 0.25f, 0, static_cast<int>(tileCount) - 1))
				{
					// Only the end that changed may move, and it must not cross the other one
					if (range[0] != static_cast<int>(m_tileRange.min))
						range[0] = std::min(range[0], range[1]);
					else
						range[1] = std::max(range[1], range[0]);
					SetTileRange({ static_cast<uint32_t>(std::max(0, range[0])), static_cast<uint32_t>(std::max(0, range[1])) });
				}
				SetItemTooltip("First and last tile of the range, counted from 0 at the top-left, left to right, then top to bottom.");
				ResetOnRightClick(__LINE__, [&] { SetTileRange({ 0, 0 }); });
			}
		}
	}

	if (CollapsingHeader("Debug"))
	{
		Checkbox("Debug Draw", &m_debugDraw);
		SetItemTooltip("Show the emission shape, direction cone and orbit rings in the viewport.");
		ResetOnRightClick(__LINE__,[&] { m_debugDraw = false; });

		TextDisabled("Shows the emission shape, fixed direction cone and orbit rings in the viewport.");
		SeparatorText("Info");
		Text("Number of particles: %zu / %zu", m_particles.size(), m_maxParticles);

		Text("Culled: %s", m_culledDbg ? "Yes" : "No");

		OBB maxBounds = OBB(m_largestRecordedBoundsOffset, m_largestRecordedBoundsExtents, glm::quat(1.0f, 0.0f, 0.0f, 0.0f));
		maxBounds = OBB::Transform(maxBounds, GetTransform().GetMatrix(Transform::Space::World));
		Graphics::Debug::DebugDraw::DrawBox(maxBounds, glm::vec4(1.0f, 0.0f, 0.0f, 0.5f), false, true);
	}

	PopItemWidth();
	PopID();
#endif
}

void ParticleEmitterComponent::GenerateParticleMesh()
{
	ZoneScoped;

	struct ParticleVertex
	{
		glm::vec3 position;
		glm::vec4 color;
		glm::vec2 size;
		float rotation;
		glm::vec2 billboardOffset;
		glm::vec4 uvRect;
	};
	
	std::vector<ParticleVertex> vertices;
	std::vector<std::uint32_t> indices;
	vertices.reserve(m_particles.size());
	indices.reserve(m_particles.size());

	glm::vec3 min = glm::vec3(std::numeric_limits<float>::max());
	glm::vec3 max = glm::vec3(std::numeric_limits<float>::lowest());

	Transform &transform = GetTransform();
	glm::mat4 worldMatrix{1.0f}, invWorldMatrix{1.0f};

	if (m_simulationSpace == SimulationSpace::World)
	{
		worldMatrix = transform.GetMatrix(Transform::Space::World);
		invWorldMatrix = glm::inverse(worldMatrix);
	}

	std::uint32_t index = 0;
	for (const Particle &p : m_particles)
	{
		glm::vec3 pos = p.position;
		glm::vec2 size = p.size;
		float rot = p.rotation;

		if (m_simulationSpace == SimulationSpace::World)
		{
			// Undo the world transform to get the local position for rendering
			pos = glm::vec3(invWorldMatrix * glm::vec4(pos, 1.0f));
		}

		// Conservative bounds: a square of the larger dimension covers any rotation of the quad, plus the billboard offset
		const float extent = std::max(size.x, size.y) * 0.5f + glm::length(m_billboardOffset);
		min = glm::min(min, pos - glm::vec3(extent));
		max = glm::max(max, pos + glm::vec3(extent));

		vertices.emplace_back(
			pos,
			p.color,
			size,
			rot,
			m_billboardOffset,
			TileUVRect(p)
		);
		indices.emplace_back(index++);
	}

	const std::span<const std::byte> bytes = std::as_bytes(std::span<const ParticleVertex>(vertices));

	m_particleMesh = std::make_shared<const Common::DynamicMeshData>(Common::DynamicMeshData{
		.vertexStride = sizeof(ParticleVertex),
		.attributes = {
			{.location = 0, .format = Common::VertexFormat::Float3, .offset = offsetof(ParticleVertex, position)},
			{.location = 1, .format = Common::VertexFormat::Float4, .offset = offsetof(ParticleVertex, color)},
			{.location = 2, .format = Common::VertexFormat::Float2, .offset = offsetof(ParticleVertex, size)},
			{.location = 3, .format = Common::VertexFormat::Float1, .offset = offsetof(ParticleVertex, rotation)},
			{.location = 4, .format = Common::VertexFormat::Float2, .offset = offsetof(ParticleVertex, billboardOffset)},
			// location 4 is the billboard offset, which the shaders do not read
			{.location = 5, .format = Common::VertexFormat::Float4, .offset = offsetof(ParticleVertex, uvRect)}
		},
		.vertexData = { bytes.begin(), bytes.end() },
		.indices = std::move(indices),
		.topology = Common::MeshTopology::Points
	});

	// If bounds is empty, set it to a small box around the emitter so that the mesh is still visible
	if (m_particles.size() <= 0 || min.x >= max.x - 1.0e-6f || min.y >= max.y - 1.0e-6f || min.z >= max.z - 1.0e-6f)
	{
		min = m_minBoundsOffset - m_minBoundsExtents;
		max = m_minBoundsOffset + m_minBoundsExtents;
	}
	
	if (m_pauseIfUnseen)
	{
		bool inEditor = EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::InEditor);
		if (inEditor)
			inEditor = !EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::InPlayMode);

		if (!inEditor &&!m_wasSeenLastFrame)
		{
			// If the emitter was not seen last frame, use the largest recorded bounds instead of the current bounds to avoid popping in/out of view
			min = glm::min(m_largestRecordedBoundsOffset - m_largestRecordedBoundsExtents, min);
			max = glm::max(m_largestRecordedBoundsOffset + m_largestRecordedBoundsExtents, max);
		}
	}

	UpdateBounds(min, max);
}
