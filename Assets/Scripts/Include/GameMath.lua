local M = {}

function M.clamp(a, b, c)
	if type(a) == "number" then
		if a <= b then
			return b
		elseif a >= c then
			return c
		else
			return a
		end
	else
		local tbl = {}
		for k, v in pairs(a) do
			if type(v) == "number" then
				tbl[k] = M.clamp(v, b[k], c[k])
			else
				tbl[k] = v
			end
		end
		return tbl
	end
end

-- Softly clamps a value towards a minimum
--
-- value - the current value
-- softMin - the soft minimum threshold
-- hardMin - the hard minimum limit
-- falloff - the rate at which the value approaches the hard minimum
function M.softFloor(value, softMin, hardMin, falloff)
    if value >= softMin then
        return value
    end

    local range = softMin - hardMin
    return hardMin + range * math.exp(-(softMin - value) / falloff)
end

-- Softly clamps a value towards a maximum
--
-- value - the current value
-- softMax - the soft maximum threshold
-- hardMax - the hard maximum limit
-- falloff - the rate at which the value approaches the hard maximum
function M.softCeil(value, softMax, hardMax, falloff)
    if value <= softMax then
        return value
    end

    local range = hardMax - softMax
    return hardMax - range * math.exp(-(value - softMax) / falloff)
end

function M.softClamp(value, hardMin, softMin, softMax, hardMax, falloff)
    if value < softMin then
        return M.softFloor(value, softMin, hardMin, falloff)
    elseif value > softMax then
        return M.softCeil(value, softMax, hardMax, falloff)
    else
        return value
    end
end

-- Smoothly clamps a value between b and c based on t (0-1)
--
-- a - start value
-- b - minimum bound
-- c - maximum bound
-- t - interpolation factor (0-1)
function M.smoothClamp(a, b, c, t)
	if type(a) == "number" then
		return M.clamp(a + (b - a) * t, b, c)
	else
		local tbl = {}
		for k, v in pairs(a) do
			if type(v) == "number" then
				tbl[k] = M.smoothClamp(v, b[k], c[k], t)
			else
				tbl[k] = v
			end
		end
		return tbl
	end
end

function M.sign(a)
	if type(a) == "number" then
		if a > 0.0 then
			return 1.0
		elseif a < 0.0 then
			return -1.0
		else
			return 0.0
		end
	else
		local tbl = {}
		for k, v in pairs(a) do
			if type(v) == "number" then
				tbl[k] = M.sign(v)
			else
				tbl[k] = v
			end
		end
		
		return tbl
	end
end

function M.lerp(a, b, t)
	if type(a) == "number" then
		return (a + (b - a) * t)
	else
		local tbl = {}
		for k, v in pairs(a) do
			if type(v) == "number" then
				tbl[k] = v + (b[k] - v) * t
			else
				tbl[k] = v
			end
		end
		
		return tbl
	end
end

-- Framerate independent exponential decay function
--[[
	a - start value
	b - end value
	d - decay rate (common range 1 - 25)
	dT - delta time
--]]
function M.expDecay(a, b, d, dT)
	if type(a) == "number" then
		return (b + (a - b) * math.exp(-d * dT))
	else
		local tbl = {}
		for k, v in pairs(a) do
			if type(v) == "number" then
				tbl[k] = M.expDecay(v, b[k], d, dT)
			else
				tbl[k] = v
			end
		end
		return tbl
	end
end

-- Generate a random number in the range [-1, 1]
function M.randomSigned()
	return (math.random() * 2.0) - 1.0
end

-- Generate a random number with a normal distribution in the range [-1, 1]
function M.randomND()
   local x
   repeat
      x = (math.sqrt(math.log(1 / math.random())) * math.cos(math.pi * math.random()) * 1.5) / 5.0
   until x > -1.0 and x <= 1.0
   return x
end

-- Remap a value from one range to another
function M.remap(val, aMin, aMax, bMin, bMax)
	return (val - aMin) * (bMax - bMin) / (aMax - aMin) + bMin;
end

-- Interpolate between angles in degrees
function M.rot_lerp(a, b, weight)
    local shortest = ((a - b) + 180.0) % 360.0 - 180.0
    return (b + (shortest * weight)) % 360.0
end

return M