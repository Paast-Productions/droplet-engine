#pragma once

#include <glm/glm.hpp>

#include <Math/Bounds/Frustum.hpp>
#include <Math/Bounds/Ray.hpp>

namespace Droplet::Scene
{
	// Forward declarations
	class Component;
}

namespace Droplet::Common
{
	/// Projection type for a camera
	enum class Projection
	{
		Perspective,
		Orthographic 
	};
	
	/// @brief This class handles view and projection of the rendering
	class Camera
	{
	public:
		/// @brief Camera Constructor
		/// @param p_position Position of the Camera
		/// @param p_fwd Forward vector of the Camera
		/// @param p_up Up-vector of the Camera
		/// @param p_fov Horizontal field of view in degrees
		/// @param p_aspect Aspect ratio of the camera (width / height)
		/// @param p_planes Near and far planes
		Camera(glm::vec3 p_position = glm::vec3(0, 0, 0),
			glm::vec3 p_fwd = glm::vec3(0, 0, 1),
			glm::vec3 p_up = glm::vec3(0, 1, 0),
			float p_fov = 45.0f, 
			float p_aspect = 1.0f,
			glm::vec2 p_planes = glm::vec2(0.1f, 100.0f));

		/// @brief Apply movement inputs on the camera
		/// @param p_direction A vector of the direction of which to apply velocity
		/// @param p_deltaTime Frame rate based value to multply the cameras velocity
		void Move(glm::vec3 p_direction,
			float p_deltaTime);
		
		/// @brief Apply mouse rotation on the camera
		/// @param p_xOffset Horizontal rotation offset
		/// @param p_yOffset Vertical rotation offset
		/// @param p_up World up
		/// @param p_constrainPitch Bool that determines if the camera can rotate upwards indefinitely
		void Rotate(float p_xOffset,
			float p_yOffset,
			glm::vec3 p_up = glm::vec3(0,1,0),
			bool p_constrainPitch = true);

		void SetOwner(std::weak_ptr<Droplet::Scene::Component> p_owner) { m_owner = p_owner; }
		[[nodiscard]] std::weak_ptr<Droplet::Scene::Component> GetOwner() const { return m_owner; }

		/// @brief Get the camera position
		/// @returns glm::vec3 camera position
		[[nodiscard]] glm::vec3 GetPosition() const { return m_position; }

		[[nodiscard]] glm::quat GetOrientation() const;
		
		/// @brief Get the vector of the direction the camera is facing
		/// @returns glm::vec3 Vector of which the camera is facing 
		[[nodiscard]] glm::vec3 GetForward() const { return m_forward; }
		
		/// @brief Get the value of the direction to the right of the camera
		/// @returns glm::vec3 Vector to the right of the camera
		[[nodiscard]] glm::vec3 GetRight() const { return m_right; }
		
		/// @brief Get the value of the direction above the camera
		/// @returns glm::vec3 Vector above the camera
		[[nodiscard]] glm::vec3 GetUp() const { return m_up; }

		/// @brief Get the frustum of the camera
		/// @returns A frustum of the camera
		[[nodiscard]] Math::Frustum GetFrustum() const;
		
		/// @brief Get the ray of the camera
		/// @return A ray of the camera
		[[nodiscard]] Math::Ray GetRay() const;

		/// @brief Return the view matrix
		/// @returns A view matrix
		[[nodiscard]] glm::mat4 GetViewMatrix() const;

		/// @brief Getter function for the projection matrix
		/// @returns A projection matrix
		[[nodiscard]] glm::mat4 GetProjectionMatrix() const;

		/// @brief Gets the horizontal field of view (FOV) of the camera in degrees.
		[[nodiscard]] float GetFOV() const { return m_fov; }

		/// @brief Gets the aspect ratio of the camera.
		[[nodiscard]] float GetAspect() const { return m_aspect; }

		/// @brief Gets the near and far clipping planes of the camera. 
		[[nodiscard]] glm::vec2 GetPlanes() const { return m_planes; }

		[[nodiscard]] glm::vec4 GetClearColor() const { return m_clearColor; }
		
		[[nodiscard]] Projection GetProjection() const { return m_projection; }
		
		[[nodiscard]] float GetOrthographicHeight() const { return m_orthographicHeight; }
		
		void SetProjection(Projection p_projection) { m_projection = p_projection; }

		/// @brief Sets the position of the camera in world space.
		/// @param p_position Position in world space to set
		void SetPosition(const glm::vec3 &p_position) { m_position = p_position; }

		/// @brief Sets the orientation of the camera using yaw and pitch angles in degrees.
		/// @param p_yaw Yaw of the camera
		/// @param p_pitch Pitch of the camera
		/// @param p_up Up vector
		void SetOrientation(float p_yaw,
			float p_pitch,
			glm::vec3 p_up = glm::vec3(0,1,0));

		/// @brief Sets the orientation of the camera using forward and up vectors.
		/// @param p_fwd Forward vector of camera
		/// @param p_up Up vector 
		void SetOrientation(glm::vec3 p_fwd,
			glm::vec3 p_up);

		/// @brief Sets the orientation of the camera using a quaternion.
		/// @param p_orientation Orientation quaternion
		void SetOrientation(glm::quat p_orientation);

		/// @brief Sets the horizontal field of view (FOV) of the camera in degrees.
		/// @param p_fov Camera field of view
		void SetFOV(float p_fov) { m_fov = p_fov; }

		/// @brief Sets the aspect ratio of the camera.
		/// @param p_aspect Camera aspect ratio
		void SetAspect(float p_aspect) { m_aspect = p_aspect; }

		/// @brief Sets the height of the orthographic projection
		/// @param p_height The new height
		void SetOrthographicHeight(float p_height) { m_orthographicHeight = p_height; }
		
		// TODO: (RENDERING) <REFACTOR>
		// The constructor takes a glm::vec2. Therefore either the ctor or this function should be changed
		
		/// @brief Sets the near and far clipping planes of the camera. 
		/// @param p_near  
		void SetPlanes(float p_near, 
			float p_far) { m_planes = glm::vec2(p_near, p_far); }

		/// @brief Sets the rgb values for the clear color of the camera
		/// @param p_r Red
		/// @param p_g Green
		/// @param p_b Blue
		void SetClearColor3(float p_r, float p_g, float p_b) {
			m_clearColor = glm::vec4(glm::vec3(p_r, p_g, p_b), m_clearColor.a);
		}

		/// @brief Sets the rgba values for the clear color of the camera
		/// @param p_r Red
		/// @param p_g Green
		/// @param p_b Blue
		/// @param p_a Alpha
		void SetClearColor4(float p_r, float p_g, float p_b, float p_a) {
			m_clearColor = glm::vec4(p_r, p_g, p_b, p_a);
		}
		
		// TODO: </REFACTOR>
		
		/// @brief Converts a 2D position in normalized device coordinates (NDC) to a 3D ray in world space.
		/// @param p_viewPos A 2D position in normalized device coordinates (NDC), where (0, 0) is the top-left corner and (1, 1) is the bottom-right corner of the viewport.
		/// @return A 3D ray in world space originating from the camera position and passing through the specified NDC position.
		[[nodiscard]] Math::Ray GetViewRay(const glm::vec2 &p_viewPos) const;

		/// @brief Calculates the frustum that corresponds to a specific rectangular region of the camera's view, defined in normalized device coordinates (NDC).
		/// @param minMax A 4D vector representing the minimum and maximum coordinates of the rectangular region in NDC space (x_min, y_min, x_max, y_max).
		/// @return A frustum that corresponds to the specified rectangular region of the camera's view.
		[[nodiscard]] Math::Frustum ViewRectToWorldTile(const glm::vec4 &minMax) const;

	private:
		glm::vec3 m_position {};
		glm::vec3 m_forward {};
		glm::vec3 m_up {};
		glm::vec3 m_right {};
		glm::vec2 m_planes { glm::vec2(0.1f, 100.0f) }; // near and far planes

		float m_fov { 45.0f };		// horizontal field of view in degrees
		float m_aspect { 1.0f };		// width / height
		Projection m_projection { Projection::Perspective };
		float m_orthographicHeight { 10.0f }; ///< in world units
		glm::vec4 m_clearColor{ 0.0f, 0.0f, 0.0f, 1.0f };

		std::weak_ptr<Droplet::Scene::Component> m_owner{};

		/// @brief Updates the cameras direction vectors
		void UpdateCameraVectors();
	};
}