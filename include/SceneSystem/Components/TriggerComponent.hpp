#pragma once

#include <Component.hpp>
#include <Math/Bounds/AABB.hpp>
#include <Math/Bounds/OBB.hpp>
#include <Math/Bounds/Sphere.hpp>
#include <SceneSystem/Physics/CollisionLayer.hpp>
#include <Graphics/Debug/DebugDraw.hpp>

namespace Droplet::Scene
{
    class TriggerComponent : public Component
    {
    public:
        TriggerComponent() = default;
        
        std::string_view GetTypeName() const override { return "TriggerComponent"; }

        [[nodiscard]] std::string_view GetIcon() const override { return ICON_LC_SQUARE_DASHED; }

		[[nodiscard]] CollisionLayer GetCollisionLayerMask() const { return m_collisionLayerMask; }
		void SetCollisionLayerMask(CollisionLayer p_mask) { m_collisionLayerMask = p_mask; }
        
    protected:		
        /// @brief Checks every fixed frame when to call trigger functions.
        void FixedUpdateImpl() override;
        
		/// @brief Late update function that is called after all Update functions have been called.
        void LateUpdateImpl() override;
		
        /// @brief Internal rendering function for the component's UI.
        ///
        /// Overloaded to provide a default UI for the ScriptComponent that
        /// displays the script path. Derived components can override this
        /// function to implement their own UI rendering logic.
        void RenderUIImpl() override;
        
        /// @brief Internal serialization function for the component's state.
        /// 
        /// Overloaded by derived components to implement their own serialization logic.
        /// @return A JSON object representing the component's state.
        [[nodiscard]] nlohmann::json SerializeImpl() override;

        /// @brief Internal deserialization function for the component's state.
        /// 
        /// Overloaded by derived components to implement their own deserialization logic.
        /// @param p_compJson A JSON object containing the component's state.
        void DeserializeImpl([[maybe_unused]] const nlohmann::json p_compJson) override;

        virtual void OnTriggerEnter(std::shared_ptr<Node> p_otherNode);
		virtual void OnTriggerStay(std::shared_ptr<Node> p_otherNode);
		virtual void OnTriggerExit(std::shared_ptr<Node> p_otherNode);
    
    private:
        struct Trigger
        {
            glm::vec3 offset; // Offset from node position
        };
        struct TriggerAABB : Trigger
        {
            Math::AABB aabb;
            void Draw(const glm::vec4 p_color, const bool p_depth = true, const bool p_wire = true, glm::mat4 *worldMatrix = nullptr) const
            {
                Math::AABB transformedAABB = aabb;
                if (worldMatrix)
                {
                    transformedAABB = Math::AABB::Transform(transformedAABB, *worldMatrix);
                }
                Graphics::Debug::DebugDraw::DrawBox(transformedAABB, p_color, p_depth, p_wire);
            }
        };
        struct TriggerOBB : Trigger
        {
            Math::OBB obb;
            void Draw(const glm::vec4 p_color, const bool p_depth = true, const bool p_wire = true, glm::mat4 *worldMatrix = nullptr) const
            {
                Math::OBB transformedOBB = obb;
                if (worldMatrix)
                {
                    transformedOBB = Math::OBB::Transform(transformedOBB, *worldMatrix);
                }

                Graphics::Debug::DebugDraw::DrawBox(transformedOBB, p_color, p_depth, p_wire);
            }
        };
        struct TriggerSphere : Trigger
        {
            Math::Sphere sphere;
            void Draw(const glm::vec4 p_color, const bool p_depth = true, const bool p_wire = true, glm::mat4 *worldMatrix = nullptr) const
            {
                Math::Sphere transformedSphere = sphere;
                if (worldMatrix)
                {
                    transformedSphere = Math::Sphere::Transform(transformedSphere, *worldMatrix);
                }

                if (p_wire)
                {
                    Graphics::Debug::DebugDraw::DrawCircle(transformedSphere.center, glm::vec3(1.0f, 0.0f, 0.0f), transformedSphere.radius, p_color, 16, p_depth, true);
                    Graphics::Debug::DebugDraw::DrawCircle(transformedSphere.center, glm::vec3(0.0f, 1.0f, 0.0f), transformedSphere.radius, p_color, 16, p_depth, true);
                    Graphics::Debug::DebugDraw::DrawCircle(transformedSphere.center, glm::vec3(0.0f, 0.0f, 1.0f), transformedSphere.radius, p_color, 16, p_depth, true);
                    Graphics::Debug::DebugDraw::DrawCircle(transformedSphere.center, glm::vec3(1.0f, 0.0f, 1.0f), transformedSphere.radius, p_color, 16, p_depth, true);
                    Graphics::Debug::DebugDraw::DrawCircle(transformedSphere.center, glm::vec3(1.0f, 0.0f, -1.0f), transformedSphere.radius, p_color, 16, p_depth, true);
                }
                else
                {
                    Graphics::Debug::DebugDraw::DrawSphere(transformedSphere,p_color, 1, p_depth);
                }
            }
        };
        
#ifdef _EDITOR
        /// @brief Add a type of shape
        /// @param p_currentShape Chosen shape type
        void AddShape(int &p_currentShape);
        
        /// @brief Lists shapes and option to remove shape
        /// @param p_currentShape Chosen shape type
        /// @return Index of selected shape
        int ListShapes(const int p_currentShape);
#endif
        
		bool m_updatedThisFrame = false;
        bool m_isColliding = false;
		bool m_scaleTriggersWithNode = true;
        std::vector<std::weak_ptr<Node>> m_collidingNodes;

		CollisionLayer m_collisionLayerMask = CollisionLayer::All;
        
        // Trigger shapes
        std::vector<TriggerAABB> m_AABBs;
        std::vector<TriggerOBB> m_OBBs;
        std::vector<TriggerSphere> m_spheres;
    };
} 
