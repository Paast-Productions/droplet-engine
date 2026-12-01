#pragma once

#include <sol/sol.hpp>

namespace Droplet::Script::Bindings
{
	/// @brief Registers the UI canvas, its elements and their enums with Lua.
	void RegisterUI(sol::state_view p_luaState);
}
