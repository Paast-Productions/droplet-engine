#pragma once

#include <string>
#include <string_view>

#include <SceneSystem/Component.hpp>
#include <ScriptSystem/ScriptSystem.hpp>
#include <json/json.hpp>

namespace Droplet::Scene
{
    /// @brief Component that attaches a Lua script to a Node.
    ///
    /// ScriptComponent connects a scene Node to a Lua script. It stores the
    /// path to the associated script and forwards script lifecycle operations
    /// to the ScriptSystem.
    ///
    /// A Lua script attached through a ScriptComponent can implement behavior
    /// such as movement, animation, interaction, or other game-specific logic.
    /// The component participates in the Node lifecycle through its Start()
    /// and Update() functions.
    class ScriptComponent : public Component
    {
    public:
        ScriptComponent() = default;
        ~ScriptComponent() = default;

        /// @brief Gets the type name of the component.
        /// @return The type name of the component.
        std::string_view GetTypeName() const override { return "ScriptComponent"; }

        [[nodiscard]] std::string_view GetIcon() const override { return ICON_LC_SCROLL_TEXT; }

        [[nodiscard]] std::string GetHierarchyInfo() const override { return GetScriptPath(); }

        /// @brief Gets the path of the associated Lua script.
        ///
        /// @return Reference to the stored script path.
        [[nodiscard]] const std::string &GetScriptPath() const;

		/// @brief Sets the path of the associated Lua script.
        ///
		/// @param p_scriptPath Path to the Lua script to associate with this component.
		void SetScriptPath(const std::string &p_scriptPath);

        /// @brief Gets the Lua environment of the attached script.
        ///
        /// The returned table is the script's own environment, so reading and
        /// writing its fields reads and writes the script's variables.
        /// @return Environment table, or an empty optional if no script is attached.
        [[nodiscard]] sol::optional<sol::table> GetEnvironment();

        /// @brief Detaches the script from this component.
        ///
        /// Removes the relationship between this component and its associated
        /// script instance.
        void DetachScript();

        /// @brief Calls a Lua function on the associated script.
        ///
        /// The function is looked up by name in the script environment and
        /// the provided arguments are forwarded to the Lua function.
        ///
        /// @tparam Args Types of the arguments passed to the Lua function.
        /// @param p_functionName Name of the Lua function to call.
        /// @param p_args Arguments to forward to the Lua function.
        /// @return Result of the protected Lua function call.
        template<typename... Args>
        sol::protected_function_result Call( const std::string &p_functionName, Args&&... p_args);

    protected: 

        /// @brief Starts the associated Lua script.
        /// Called when the component is started and forwards the start
        /// operation to the scripting system.
        void StartImpl() override;

        /// @brief Updates the associated Lua script.
        /// Called during the Node's update cycle and forwards the update to
        /// the scripting system.
        void UpdateImpl() override;

		/// @brief Internal rendering function for the component's UI.
		///
		/// Overloaded to provide a default UI for the ScriptComponent that
		/// displays the script path. Derived components can override this
		/// function to implement their own UI rendering logic.
		void RenderUIImpl() override;

		void DestroyImpl() override;

        void AttachScript(const std::string p_scriptPath);

        nlohmann::json SerializeImpl() override;

        void DeserializeImpl(const nlohmann::json p_compJson) override;

    private:
        /// @brief Path to the Lua script associated with this component.
        std::string m_scriptPath = "";

        Script::ScriptInstance *m_scriptInstance;

        bool m_started = true;
    };

    /// @brief Calls a Lua function on the script associated with the component.
    ///
    /// The call is forwarded to the global ScriptSystem, which locates the
    /// script instance associated with this component and invokes the requested
    /// Lua function.
    ///
    /// @tparam Args Types of the arguments passed to the Lua function.
    /// @param p_functionName Name of the Lua function to call.
    /// @param p_args Arguments to forward to the Lua function.
    /// @return Result of the protected Lua function call.
    template<typename ...Args>
    inline sol::protected_function_result ScriptComponent::Call(const std::string &p_functionName, Args&& ...p_args)
    {
        return Droplet::Script::ScriptSystem::Get().Call(
            this,
            p_functionName,
            std::forward<Args>(p_args)...
        );
    }
}