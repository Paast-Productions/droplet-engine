#pragma once
#include "SceneManager.hpp"
#include <SceneSystem/BehaviourFactory.hpp>
#include <json/json.hpp>

namespace Droplet::Editor
{
    class EditorContext;
}

namespace Droplet::Scene
{
    /// @brief Base class for game-level behaviours.
    ///
    /// Behaviour provides a common interface for logic that is attached to
    /// the game.
    /// The main distinction is that Components are
    /// attached to Nodes, while Behaviours are attached to the game and can
    /// operate on the scene through the SceneManager.
    ///
    /// Behaviours can be derived from to implement game-level systems or logic
    /// that should not belong to a specific Node or Component.
    /// 
	/// As behaviours are not serialized with scenes, they are not automatically
    /// suited for tasks that require persistent data across runtimes.
	class Behaviour : public std::enable_shared_from_this<Behaviour>
    {
    public:
		Behaviour() = default;
        ~Behaviour() = default;

        /// @brief Gets the type name of the behaviour. 
        /// 
        /// This function must be overridden by derived classes to return the correct type name, 
        /// as it is used for serialization and identification of behaviour types.
        /// @return The type name of the behaviour.
        virtual std::string_view GetTypeName() = 0;

		/// @brief Checks if the Behaviour is a singleton.
		/// @return True if the Behaviour is a singleton, false otherwise.
		virtual bool IsSingleton() { return false; }

        /// @brief Called when the Behaviour is constructed.
        void Construct();

        /// @brief Called when the Behaviour is started.
        void Start();

        /// @brief Updates the Behaviour before the scene's update.
        ///
        /// @param p_deltaTime Time elapsed since the previous update, in seconds.
        void PreUpdate();

        /// @brief Updates the Behaviour after the scene's update.
        ///
        /// @param p_deltaTime Time elapsed since the previous update, in seconds.
        void PostUpdate();

        /// @brief Renders this behaviour's editor UI.
        ///
        /// The inspector calls this public wrapper; derived behaviours provide
        /// their controls by overriding RenderUIImpl().
        void RenderUI();

        /// @brief Sets the SceneManager used by the Behaviour.
        ///
        /// The SceneManager provides the Behaviour with access to the current
        /// scene and its scene-level functionality.
        ///
        /// @param sceneManager SceneManager associated with the game.
        void SetSceneManager(SceneManager *sceneManager);

		/// @brief Gets the SceneManager associated with the Behaviour.
        ///
		/// @return Pointer to the SceneManager associated with the Behaviour.
		[[nodiscard]] SceneManager *GetSceneManager() const { return m_sceneManager; }

#ifdef _EDITOR
		/// @brief Gets the editor context associated with this behaviour's SceneManager.
		/// @return The editor context, or nullptr if no editor context is available.
		[[nodiscard]] Droplet::Editor::EditorContext *GetEditorContext() const;
#endif

        /// @brief Serializes the behaviour to a JSON object.
        /// @return A JSON object representing the behaviour's state.
        [[nodiscard]] nlohmann::json Serialize();

        /// @brief Deserializes the behaviour from a JSON object.
        /// @param p_behJson A JSON object containing the behaviour's state.
        void Deserialize(const nlohmann::json p_behJson);

		/// @brief Checks if the Behaviour is currently active.
		/// @return True if the Behaviour is active, false otherwise.
        [[nodiscard]] bool IsActive() const { return m_isActive; }

		/// @brief Sets the active state of the Behaviour.
		/// @param p_isActive True to activate the Behaviour, false to deactivate it.
		void SetActive(bool p_active) 
        { 
            m_isActive = p_active;

            if (m_isActive) 
            {
                if (!m_isStarted)
					Start();

                OnActivate();
            }
            else
            {
                OnDeactivate();
			}
        }
    	
		/// @brief Set whether this behavior is updated when the GamePaused flag is set
		/// @param p_updateWhilePaused True to allow the behavior to update when the GamePaused flag is set
		void SetUpdateWhilePaused(bool p_updateWhilePaused);

    protected:

        /// @brief Called when the Behaviour is constructed.
        ///
        /// Derived behaviours can override this function to perform construction logic.
        virtual void ConstructImpl() {}

        /// @brief Called when the Behaviour is started.
        ///
        /// Derived behaviours can override this function to perform initialization logic.
        virtual void StartImpl() {}

        /// @brief Updates the Behaviour before the scene's update.
        ///
		/// Overloaded by derived behaviours to implement their own pre-update logic.
        virtual void PreUpdateImpl() {}

        /// @brief Updates the Behaviour after the scene's update.
        ///
		/// Overloaded by derived behaviours to implement their own post-update logic.
        virtual void PostUpdateImpl() {}

        /// @brief Internal rendering function for the behaviour's UI.
        /// 
        /// Overloaded by derived behaviours to implement their own UI rendering logic.
        virtual void RenderUIImpl() {}

        /// @brief Internal serialization function for the behaviour's state.
        /// 
        /// Overloaded by derived behaviours to implement their own serialization logic.
        /// @return A JSON object representing the behaviour's state.
        [[nodiscard]] virtual nlohmann::json SerializeImpl() { return {}; }

        /// @brief Internal deserialization function for the behaviour's state.
        /// 
        /// Overloaded by derived behaviours to implement their own deserialization logic.
        /// @param p_behJson A JSON object containing the behaviour's state.
        virtual void DeserializeImpl([[maybe_unused]] const nlohmann::json p_behJson) {}

		/// @brief Called when the Behaviour is activated.
		virtual void OnActivate() {}

		/// @brief Called when the Behaviour is deactivated.
		virtual void OnDeactivate() {}

		/// @brief Get whether the behavior will update when the GamePaused flag is set
		/// @return boolean representing the above
		[[nodiscard]] virtual bool GetUpdateWhilePaused() const { return m_updateWhilePaused; }

    private:
        /// @brief SceneManager associated with this Behaviour.
        ///
        /// The SceneManager is not owned by the Behaviour. It provides access
        /// to the current scene and its Nodes.
        SceneManager *m_sceneManager = nullptr;

		bool m_isActive = true;
		bool m_isStarted = false;
		bool m_updateWhilePaused = false;
	
		/// @brief Check if any condition which should cause this behavior's update to be skipped is true.
		bool ShouldSkipUpdate() const;
    };
}
