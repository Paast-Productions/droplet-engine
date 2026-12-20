local M = {}

local sqrt = math.sqrt
local sin = math.sin
local cos = math.cos
local acos = math.acos
local abs = math.abs
local min = math.min
local max = math.max
local pi = math.pi

local EPSILON = 1e-8

-- ============================================================
-- VECTOR
-- ============================================================

function M.vec(x, y, z, w)
    return {
        x = x or 0,
        y = y or 0,
        z = z,
        w = z and w or nil
    }
end

function M.vAdd(a, b)
    if type(b) == "number" then
        return {
            x = a.x + b,
            y = a.y + b,
            z = a.z and a.z + b or nil,
            w = a.w and a.w + b or nil
        }
    end
    return {
        x = a.x + b.x,
        y = a.y + b.y,
        z = a.z and b.z and a.z + b.z or nil,
        w = a.w and b.w and a.w + b.w or nil
    }
end

function M.vSub(a, b)
    if type(b) == "number" then
        return {
            x = a.x - b,
            y = a.y - b,
            z = a.z and a.z - b or nil,
            w = a.w and a.w - b or nil
        }
    end
    
    return {
        x = a.x - b.x,
        y = a.y - b.y,
        z = a.z and b.z and a.z - b.z or nil,
        w = a.w and b.w and a.w - b.w or nil
    }
end

function M.vMul(a, b)
    if type(b) == "number" then
        return {
            x = a.x * b,
            y = a.y * b,
            z = a.z and a.z * b or nil,
            w = a.w and a.w * b or nil
        }
    end

    return {
        x = a.x * b.x,
        y = a.y * b.y,
        z = a.z and b.z and a.z * b.z or nil,
        w = a.w and b.w and a.w * b.w or nil
    }
end

function M.vDiv(a, b)
    if type(b) == "number" then
        return M.vMul(a, 1 / b)
    end

    return {
        x = a.x / b.x,
        y = a.y / b.y,
        z = a.z and b.z and a.z / b.z or nil,
        w = a.w and b.w and a.w / b.w or nil
    }
end

function M.vDot(a, b)
    local result = a.x*b.x + a.y*b.y

    if a.z and b.z then
        result = result + a.z*b.z
    end

    if a.w and b.w then
        result = result + a.w*b.w
    end

    return result
end

function M.vCross(a, b)
    return {
        x = a.y*b.z - a.z*b.y,
        y = a.z*b.x - a.x*b.z,
        z = a.x*b.y - a.y*b.x
    }
end

function M.vLenSqr(v)
    return M.vDot(v, v)
end

function M.vLen(v)
    return sqrt(M.vLenSqr(v))
end

function M.vNorm(v)
    local len = M.vLen(v)

    if len < EPSILON then
        return M.vMul(v, 0)
    end

    return M.vDiv(v, len)
end

function M.vDist(a, b)
    return M.vLen(M.vSub(a, b))
end

function M.vLerp(a, b, t)
    return M.vAdd(a, M.vMul(M.vSub(b, a), t))
end

function M.vReflect(v, normal)
    return M.vSub(v, M.vMul(normal, 2 * M.vDot(v, normal)))
end

-- ============================================================
-- MATRIX (4x4)
-- ============================================================

function M.mIdentity()
    return {
        m00=1, m01=0, m02=0, m03=0,
        m10=0, m11=1, m12=0, m13=0,
        m20=0, m21=0, m22=1, m23=0,
        m30=0, m31=0, m32=0, m33=1
    }
end

function M.mMul(a, b)
    local result = {}

    for r = 0, 3 do
        for c = 0, 3 do
            local sum = 0

            for k = 0, 3 do
                sum = sum +
                    a["m"..r..k] * b["m"..k..c]
            end

            result["m"..r..c] = sum
        end
    end

    return result
end

function M.mTranspose(m)
    local result = {}

    for r = 0, 3 do
        for c = 0, 3 do
            result["m"..r..c] = m["m"..c..r]
        end
    end

    return result
end

function M.mTranslate(v)
    local m = M.mIdentity()

    m.m03 = v.x
    m.m13 = v.y
    m.m23 = v.z or 0

    return m
end

function M.mScale(v)
    local m = M.mIdentity()

    m.m00 = v.x
    m.m11 = v.y
    m.m22 = v.z or 1

    return m
end

function M.mRotateX(angle)
    local c, s = cos(angle), sin(angle)

    return {
        m00=1, m01=0,  m02=0,  m03=0,
        m10=0, m11=c,  m12=-s, m13=0,
        m20=0, m21=s,  m22=c,  m23=0,
        m30=0, m31=0,  m32=0,  m33=1
    }
end

function M.mRotateY(angle)
    local c, s = cos(angle), sin(angle)

    return {
        m00=c,  m01=0, m02=s,  m03=0,
        m10=0,  m11=1, m12=0,  m13=0,
        m20=-s, m21=0, m22=c,  m23=0,
        m30=0,  m31=0, m32=0,  m33=1
    }
end

function M.mRotateZ(angle)
    local c, s = cos(angle), sin(angle)

    return {
        m00=c,  m01=-s, m02=0, m03=0,
        m10=s,  m11=c,  m12=0, m13=0,
        m20=0,  m21=0,  m22=1, m23=0,
        m30=0,  m31=0,  m32=0,  m33=1
    }
end

function M.mTransformPoint(m, v)
    local x = m.m00*v.x + m.m01*v.y +
              m.m02*(v.z or 0) + m.m03

    local y = m.m10*v.x + m.m11*v.y +
              m.m12*(v.z or 0) + m.m13

    local z = m.m20*v.x + m.m21*v.y +
              m.m22*(v.z or 0) + m.m23

    local w = m.m30*v.x + m.m31*v.y +
              m.m32*(v.z or 0) + m.m33

    if abs(w) > EPSILON then
        x, y, z = x/w, y/w, z/w
    end

    return {x=x, y=y, z=z}
end

function M.mTransformDirection(m, v)
    return {
        x = m.m00*v.x + m.m01*v.y + m.m02*(v.z or 0),
        y = m.m10*v.x + m.m11*v.y + m.m12*(v.z or 0),
        z = m.m20*v.x + m.m21*v.y + m.m22*(v.z or 0)
    }
end

-- ============================================================
-- QUATERNION
-- ============================================================

function M.quat(x, y, z, w)
    return {
        x = x or 0,
        y = y or 0,
        z = z or 0,
        w = w == nil and 1 or w
    }
end

function M.qMul(a, b)
    return {
        x = a.w*b.x + a.x*b.w + a.y*b.z - a.z*b.y,
        y = a.w*b.y - a.x*b.z + a.y*b.w + a.z*b.x,
        z = a.w*b.z + a.x*b.y - a.y*b.x + a.z*b.w,
        w = a.w*b.w - a.x*b.x - a.y*b.y - a.z*b.z
    }
end

function M.qDot(a, b)
    return a.x*b.x + a.y*b.y + a.z*b.z + a.w*b.w
end

function M.qLen(q)
    return sqrt(M.qDot(q, q))
end

function M.qNorm(q)
    local len = M.qLen(q)

    if len < EPSILON then
        return M.quat()
    end

    local invLen = 1 / len
    return M.quat(q.x*invLen, q.y*invLen, q.z*invLen, q.w*invLen)
end

function M.qConjugate(q)
    return M.quat(-q.x, -q.y, -q.z, q.w)
end

function M.qInverse(q)
    local lenSq = M.qDot(q, q)

    if lenSq < EPSILON then
        return M.quat()
    end

    local c = M.qConjugate(q)

    return M.quat(
        c.x/lenSq,
        c.y/lenSq,
        c.z/lenSq,
        c.w/lenSq
    )
end

function M.qAxisAngle(axis, angle)
    axis = M.vNorm(axis)

    local half = angle * 0.5
    local s = sin(half)

    return M.quat(
        axis.x*s,
        axis.y*s,
        axis.z*s,
        cos(half)
    )
end

-- Euler XYZ, radians
function M.qEuler(x, y, z)
    local cx, sx = cos(x/2), sin(x/2)
    local cy, sy = cos(y/2), sin(y/2)
    local cz, sz = cos(z/2), sin(z/2)

    return M.quat(
        sx*cy*cz - cx*sy*sz,
        cx*sy*cz + sx*cy*sz,
        cx*cy*sz - sx*sy*cz,
        cx*cy*cz + sx*sy*sz
    )
end

function M.qRotateVector(q, v)
    q = M.qNorm(q)

    local u = {x=q.x, y=q.y, z=q.z}
    local t = M.vMul(M.vCross(u, v), 2)

    return M.vAdd(
        M.vAdd(v, M.vMul(t, q.w)),
        M.vCross(u, t)
    )
end

function M.qToMat(q)
    q = M.qNorm(q)

    local x, y, z, w = q.x, q.y, q.z, q.w

    return {
        m00=1-2*(y*y+z*z), m01=2*(x*y-z*w),   m02=2*(x*z+y*w),   m03=0,
        m10=2*(x*y+z*w),   m11=1-2*(x*x+z*z), m12=2*(y*z-x*w),   m13=0,
        m20=2*(x*z-y*w),   m21=2*(y*z+x*w),   m22=1-2*(x*x+y*y), m23=0,
        m30=0,             m31=0,             m32=0,             m33=1
    }
end

function M.qSlerp(a, b, t)
    local dot = M.qDot(a, b)

    if dot < 0 then
        b = M.quat(-b.x, -b.y, -b.z, -b.w)
        dot = -dot
    end

    dot = max(-1, min(1, dot))

    if dot > 0.9995 then
        return M.qNorm({
            x=a.x+(b.x-a.x)*t,
            y=a.y+(b.y-a.y)*t,
            z=a.z+(b.z-a.z)*t,
            w=a.w+(b.w-a.w)*t
        })
    end

    local theta = acos(dot)
    local s = sin(theta)

    local wa = sin((1-t)*theta)/s
    local wb = sin(t*theta)/s

    return M.qNorm({
        x=a.x*wa+b.x*wb,
        y=a.y*wa+b.y*wb,
        z=a.z*wa+b.z*wb,
        w=a.w*wa+b.w*wb
    })
end

-- ============================================================
-- UTILITIES
-- ============================================================

function M.clamp(v, lo, hi)
    return max(lo, min(hi, v))
end

function M.lerp(a, b, t)
    return a + (b-a)*t
end

function M.radians(degrees)
    return degrees*pi/180
end

function M.degrees(radians)
    return radians*180/pi
end

function M.lookAt(eye, target, up)
    local f = M.vNorm(M.vSub(target, eye))
    local s = M.vNorm(M.vCross(f, up))
    local u = M.vCross(s, f)

    return {
        m00=s.x,  m01=s.y,  m02=s.z,  m03=-M.vDot(s, eye),
        m10=u.x,  m11=u.y,  m12=u.z,  m13=-M.vDot(u, eye),
        m20=-f.x, m21=-f.y, m22=-f.z, m23=M.vDot(f, eye),
        m30=0,    m31=0,    m32=0,    m33=1
    }
end

return M