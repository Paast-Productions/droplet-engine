#pragma once

#include <sol/sol.hpp>

namespace Droplet::Script::Bindings
{
	void RegisterComponents(sol::state_view p_luaState);
	void RegisterCameraComponent(sol::state_view p_luaState);
	void RegisterMeshComponent(sol::state_view p_luaState);
	void RegisterPhysicsComponent(sol::state_view p_luaState);
	void RegisterHealthComponent(sol::state_view p_luaState);
	void RegisterHazardComponent(sol::state_view p_luaState);
	void RegisterPlayerComponent(sol::state_view p_luaState);
	void RegisterPlayerBehaviour(sol::state_view p_luaState);
	void RegisterTextComponent(sol::state_view p_luaState);
	void RegisterLightComponent(sol::state_view p_luaState);
	void RegisterPauseBehaviour(sol::state_view p_luaState);
    
    void RegisterAudioBehaviour(sol::state_view p_luaState);
	void RegisterAudioPlayerComponent(sol::state_view p_luaState);
	void RegisterAudioEmitterComponent(sol::state_view p_luaState);
	void RegisterScriptComponent(sol::state_view p_luaState);
	void RegisterParticleEmitterComponent(sol::state_view p_luaState);
	void RegisterUIElementComponent(sol::state_view p_luaState);
	void RegisterUIButtonComponent(sol::state_view p_luaState);
	void RegisterScriptComponent(sol::state_view p_luaState);
}