-- Tracy profiler build options. Every project that uses Tracy takes its defines from TracyDefines(), so the engine,
-- the editor, the game and the Tracy client library always agree on them.

newoption {
	trigger = "tracy",
	value = "STATE",
	description = "Tracy profiler (default: on)",
	allowed = {
		{ "on", "Profile with Tracy" },
		{ "off", "No profiling: the Tracy macros compile to nothing" }
	}
}

newoption {
	trigger = "tracy-features",
	value = "LIST",
	description = "Comma-separated Tracy features, with --tracy=on (default: all): memory, fibers, on-demand, gpu. Use none for no features"
}

-- Feature name -> define it enables
local TRACY_FEATURES = {
	["memory"] = "TRACY_MEMORY",
	["fibers"] = "TRACY_FIBERS",
	["on-demand"] = "TRACY_ON_DEMAND",
	["gpu"] = "DROPLET_TRACY_GPU" -- Vulkan GPU zones
}

local TRACY_FEATURE_ORDER = { "memory", "fibers", "on-demand", "gpu" }

--- @return the defines of the Tracy configuration selected on the command line
function TracyDefines()
	local state = _OPTIONS["tracy"] or "on"
	local requested = _OPTIONS["tracy-features"]

	if state == "off" then
		if requested ~= nil then
			error("--tracy-features needs --tracy=on")
		end
		return {}
	end

	local names = TRACY_FEATURE_ORDER
	if requested ~= nil then
		names = {}
		if requested ~= "none" then
			for name in string.gmatch(requested, "[^,%s]+") do
				if not TRACY_FEATURES[name] then
					error("Unknown Tracy feature '" .. name .. "': expected memory, fibers, on-demand, gpu or none")
				end
				table.insert(names, name)
			end
		end
	end

	local defines = { "TRACY_ENABLE" }
	for _, name in ipairs(names) do
		table.insert(defines, TRACY_FEATURES[name])
	end
	return defines
end
