---@type Node
self = nil

function OnStart() end

---@param dt number
function OnUpdate(dt) end

---@param dt number
function OnTrigger(dt) end

---@enum TransformSpace
TransformSpace = {
	Local = 0,
	World = 1
}

---@enum ImGuiWindowFlags
ImGuiWindowFlags = {
	None = 0,
	NoTitleBar = 1,
	NoResize = 2,
	NoMove = 4,
	NoScrollbar = 8,
	NoScrollWithMouse = 16,
	NoCollapse = 32,
	AlwaysAutoResize = 64,
	NoBackground = 128,
	NoSavedSettings = 256,
	NoMouseInputs = 512,
	MenuBar = 1024,
	HorizontalScrollbar = 2048,
	NoFocusOnAppearing = 4096,
	NoBringToFrontOnFocus = 8192,
	AlwaysVerticalScrollbar = 16384,
	AlwaysHorizontalScrollbar = 32768,
	NoNavInputs = 65536,
	NoNavFocus = 131072,
	UnsavedDocument = 262144,
	NoDocking = 524288,
	NoNav = 196608,
	NoDecoration = 43,
	NoInputs = 197120
}

---@enum ImGuiChildFlags
ImGuiChildFlags = {
	None = 0,
	Borders = 1,
	AlwaysUseWindowPadding = 2,
	ResizeX = 4,
	ResizeY = 8,
	AutoResizeX = 16,
	AutoResizeY = 32,
	AlwaysAutoResize = 64,
	FrameStyle = 128,
	NavFlattened = 256
}

---@enum IntersectType
IntersectType = {
	None = 0,
	Intersects = 1,
	Contains = 2
}

---@class Node
Node = {}

---@param child Node
---@param keepWorldPos bool|nil
---@param makeRoot bool|nil
function Node:RemoveChild(child, keepWorldPos, makeRoot)
end

function Node:Destroy()
end

---@return PlayerData
function Node:GetPlayerData()
    return nil
end

---@return string
function Node:GetName()
    return ""
end

---@return integer
function Node:GetID()
    return nil
end

---@return Transform
function Node:GetTransform()
    return nil
end

---@return Scene
function Node:GetScene()
    return nil
end

---@return bool
function Node:IsActive()
    return nil
end

---@return bool
function Node:IsActiveSelf()
    return nil
end

---@param state bool
function Node:SetActiveSelf(state)
end

---@return Node
function Node:GetParent()
    return nil
end

---@param recursive bool|nil
---@return table
function Node:GetChildren(recursive)
    return nil
end

---@param name string
---@param recursive bool|nil
---@return Node
function Node:GetChildByName(name, recursive)
    return nil
end

---@return HazardComponent
function Node:GetHazardComponent()
    return nil
end

---@return CollectibleTypeComponent
function Node:GetCollectibleTypeComponent()
    return nil
end

---@return InteractableComponent
function Node:GetInteractableComponent()
    return nil
end

---@return LadderComponent
function Node:GetLadderComponent()
    return nil
end

---@param name string
---@return AudioEmitterComponent
function Node:GetAudioEmitter(name)
    return nil
end

---@param name string
---@return AudioPlayerComponent
function Node:GetAudioPlayer(name)
    return nil
end

---@return CameraComponent
function Node:GetCameraComponent()
    return nil
end

---@return MeshComponent
function Node:GetMeshComponent()
    return nil
end

---@return PhysicsComponent
function Node:GetPhysicsComponent()
    return nil
end

---@return LightComponent
function Node:GetLightComponent()
    return nil
end

---@return ParticleEmitterComponent
function Node:GetParticleEmitterComponent()
    return nil
end

---@param scriptPath string
---@return ScriptComponent
function Node:GetScriptComponent(scriptPath)
    return nil
end

---@return HealthComponent
function Node:GetHealthComponent()
    return nil
end

---@return PlayerComponent
function Node:GetPlayerComponent()
    return nil
end

---@return PlayerBehaviour
function Node:GetPlayerBehaviour()
    return nil
end

---@return AudioBehaviour
function Node:GetAudioBehaviour()
    return nil
end

---@return PauseBehaviour
function Node:GetPauseBehaviour()
    return nil
end

---@return TextComponent
function Node:GetTextComponent()
    return nil
end

---@return UIElementComponent
function Node:GetUIElementComponent()
    return nil
end

---@return UIButtonComponent
function Node:GetUIButtonComponent()
    return nil
end

---@return UIQuitComponent
function Node:GetUIQuitComponent()
    return nil
end

---@return PodComponent
function Node:GetPodComponent()
    return nil
end

---@class Transform
Transform = {}

---@param space TransformSpace|nil
---@return Vec3
function Transform:GetPosition(space)
    return nil
end

---@param space TransformSpace|nil
---@return Quat
function Transform:GetRotation(space)
    return nil
end

---@param space TransformSpace|nil
---@return Vec3
function Transform:GetEuler(space)
    return nil
end

---@return Vec3
function Transform:GetScale()
    return nil
end

---@param space TransformSpace|nil
---@return Mat4
function Transform:GetMatrix(space)
    return nil
end

---@return boolean
function Transform:IsDirty()
    return false
end

---@param space TransformSpace|nil
---@return Vec3
function Transform:GetUp(space)
    return nil
end

---@param space TransformSpace|nil
---@return Vec3
function Transform:GetRight(space)
    return nil
end

---@param space TransformSpace|nil
---@return Vec3
function Transform:GetForward(space)
    return nil
end

---@param position Vec3
---@param space TransformSpace|nil
function Transform:SetPosition(position, space)
end

---@param rotation Quat
---@param space TransformSpace|nil
function Transform:SetRotation(rotation, space)
end

---@param euler Vec3
---@param space TransformSpace|nil
function Transform:SetEuler(euler, space)
end

---@param scale Vec3
function Transform:SetScale(scale)
end

---@param matrix Mat4
---@param space TransformSpace|nil
function Transform:SetMatrix(matrix, space)
end

function Transform:MakeDirty()
end

function Transform:RecalculateMatrices()
end

---@param amount Vec3
---@param space TransformSpace|nil
function Transform:Move(amount, space)
end

---@param rotation Quat
---@param space TransformSpace|nil
function Transform:Rotate(rotation, space)
end

---@param target Quat
---@param t number
---@param space TransformSpace|nil
function Transform:SlerpRotation(target, t, space)
end

---@param amount Vec3
function Transform:MoveRelative(amount)
end

---@param euler Vec3
function Transform:RotateEulerRelative(euler)
end

---@param euler Vec3
---@param space TransformSpace|nil
function Transform:RotateEuler(euler, space)
end

---@param scale Vec3
function Transform:AddScale(scale)
end

---@param angle number
---@param axis Vec3
---@param space TransformSpace|nil
function Transform:RotateAxis(angle, axis, space)
end

---@param target Vec3
---@param up Vec3|nil
---@param space TransformSpace|nil
function Transform:LookAt(target, up, space)
end

---@class Vec2
---@field x number
---@field y number
Vec2 = {}

---@class Vec3
---@field x number
---@field y number
---@field z number
Vec3 = {}

---@class Vec4
---@field x number
---@field y number
---@field z number
---@field w number
Vec4 = {}

---@class Quat
---@field w number
---@field x number
---@field y number
---@field z number
Quat = {}

---@class Mat3
Mat3 = {}

---@class Mat4
Mat4 = {}

---@class GLM
GLM = {}

---@param vec Vec2
---@return Vec2
function GLM.V2Abs(vec)
    return nil
end

---@param vec Vec2
---@return Vec2
function GLM.V2Sign(vec)
    return nil
end

---@param vec Vec2
---@return Vec2
function GLM.V2Floor(vec)
    return nil
end

---@param vec Vec2
---@return Vec2
function GLM.V2Trunc(vec)
    return nil
end

---@param vec Vec2
---@return Vec2
function GLM.V2Round(vec)
    return nil
end

---@param vec Vec2
---@return Vec2
function GLM.V2RoundEven(vec)
    return nil
end

---@param vec Vec2
---@return Vec2
function GLM.V2Ceil(vec)
    return nil
end

---@param vec Vec2
---@return Vec2
function GLM.V2Fract(vec)
    return nil
end

---@param vec1 Vec2
---@param vec2 Vec2
---@return Vec2
function GLM.V2Mod(vec1, vec2)
    return nil
end

---@param vec Vec2
---@param float number
---@return Vec2
function GLM.V2ModF(vec, float)
    return nil
end

---@param vec1 Vec2
---@param vec2 Vec2
---@return Vec2
function GLM.V2Min(vec1, vec2)
    return nil
end

---@param vec1 Vec2
---@param vec2 Vec2
---@return Vec2
function GLM.V2Max(vec1, vec2)
    return nil
end

---@param vec Vec2
---@param min Vec2
---@param max Vec2
---@return Vec2
function GLM.V2Clamp(vec, min, max)
    return nil
end

---@param vec Vec2
---@param float number
---@return Vec2
function GLM.V2AddF(vec, float)
    return nil
end

---@param vec Vec2
---@param float number
---@return Vec2
function GLM.V2SubF(vec, float)
    return nil
end

---@param vec Vec2
---@param float number
---@return Vec2
function GLM.V2MulF(vec, float)
    return nil
end

---@param vec Vec2
---@param float number
---@return Vec2
function GLM.V2DivF(vec, float)
    return nil
end

---@param vec1 Vec2
---@param vec2 Vec2
---@return Vec2
function GLM.V2Add(vec1, vec2)
    return nil
end

---@param vec1 Vec2
---@param vec2 Vec2
---@return Vec2
function GLM.V2Sub(vec1, vec2)
    return nil
end

---@param vec1 Vec2
---@param vec2 Vec2
---@return Vec2
function GLM.V2Mul(vec1, vec2)
    return nil
end

---@param vec1 Vec2
---@param vec2 Vec2
---@return Vec2
function GLM.V2Div(vec1, vec2)
    return nil
end

---@param vec1 Vec2
---@param vec2 Vec2
---@return number
function GLM.V2Dot(vec1, vec2)
    return 0
end

---@param vec Vec2
---@return Vec2
function GLM.V2Normalize(vec)
    return nil
end

---@param vec Vec2
---@return number
function GLM.V2Length(vec)
    return 0
end

---@param vec1 Vec2
---@param vec2 Vec2
---@return number
function GLM.V2Distance(vec1, vec2)
    return 0
end

---@param a Vec2
---@param b Vec2
---@param t number
---@return Vec2
function GLM.V2Lerp(a, b, t)
    return nil
end

---@param vec1 Vec2
---@param vec2 Vec2
---@return Vec2
function GLM.V2Reflect(vec1, vec2)
    return nil
end

---@param vec1 Vec2
---@param vec2 Vec2
---@param float number
---@return Vec2
function GLM.V2Refract(vec1, vec2, float)
    return nil
end

---@param vec Vec3
---@return Vec3
function GLM.V3Abs(vec)
    return nil
end

---@param vec Vec3
---@return Vec3
function GLM.V3Sign(vec)
    return nil
end

---@param vec Vec3
---@return Vec3
function GLM.V3Floor(vec)
    return nil
end

---@param vec Vec3
---@return Vec3
function GLM.V3Trunc(vec)
    return nil
end

---@param vec Vec3
---@return Vec3
function GLM.V3Round(vec)
    return nil
end

---@param vec Vec3
---@return Vec3
function GLM.V3RoundEven(vec)
    return nil
end

---@param vec Vec3
---@return Vec3
function GLM.V3Ceil(vec)
    return nil
end

---@param vec Vec3
---@return Vec3
function GLM.V3Fract(vec)
    return nil
end

---@param vec1 Vec3
---@param vec2 Vec3
---@return Vec3
function GLM.V3Mod(vec1, vec2)
    return nil
end

---@param vec Vec3
---@param float number
---@return Vec3
function GLM.V3ModF(vec, float)
    return nil
end

---@param vec1 Vec3
---@param vec2 Vec3
---@return Vec3
function GLM.V3Min(vec1, vec2)
    return nil
end

---@param vec1 Vec3
---@param vec2 Vec3
---@return Vec3
function GLM.V3Max(vec1, vec2)
    return nil
end

---@param vec Vec3
---@param min Vec3
---@param max Vec3
---@return Vec3
function GLM.V3Clamp(vec, min, max)
    return nil
end

---@param vec Vec3
---@param float number
---@return Vec3
function GLM.V3AddF(vec, float)
    return nil
end

---@param vec Vec3
---@param float number
---@return Vec3
function GLM.V3SubF(vec, float)
    return nil
end

---@param vec Vec3
---@param float number
---@return Vec3
function GLM.V3MulF(vec, float)
    return nil
end

---@param vec Vec3
---@param float number
---@return Vec3
function GLM.V3DivF(vec, float)
    return nil
end

---@param vec1 Vec3
---@param vec2 Vec3
---@return Vec3
function GLM.V3Add(vec1, vec2)
    return nil
end

---@param vec1 Vec3
---@param vec2 Vec3
---@return Vec3
function GLM.V3Sub(vec1, vec2)
    return nil
end

---@param vec1 Vec3
---@param vec2 Vec3
---@return Vec3
function GLM.V3Mul(vec1, vec2)
    return nil
end

---@param vec1 Vec3
---@param vec2 Vec3
---@return Vec3
function GLM.V3Div(vec1, vec2)
    return nil
end

---@param vec1 Vec3
---@param vec2 Vec3
---@return number
function GLM.V3Dot(vec1, vec2)
    return 0
end

---@param vec1 Vec3
---@param vec2 Vec3
---@return Vec3
function GLM.V3Cross(vec1, vec2)
    return nil
end

---@param vec Vec3
---@return Vec3
function GLM.V3Normalize(vec)
    return nil
end

---@param vec Vec3
---@return number
function GLM.V3Length(vec)
    return 0
end

---@param vec1 Vec3
---@param vec2 Vec3
---@return number
function GLM.V3Distance(vec1, vec2)
    return 0
end

---@param a Vec3
---@param b Vec3
---@param t number
---@return Vec3
function GLM.V3Lerp(a, b, t)
    return nil
end

---@param vec1 Vec3
---@param vec2 Vec3
---@return Vec3
function GLM.V3Reflect(vec1, vec2)
    return nil
end

---@param vec1 Vec3
---@param vec2 Vec3
---@param float number
---@return Vec3
function GLM.V3Refract(vec1, vec2, float)
    return nil
end

---@param vec Vec3
---@param quat Quat
---@return Vec3
function GLM.V3Rotate(vec, quat)
    return nil
end

---@param vec Vec4
---@return Vec4
function GLM.V4Abs(vec)
    return nil
end

---@param vec Vec4
---@return Vec4
function GLM.V4Sign(vec)
    return nil
end

---@param vec Vec4
---@return Vec4
function GLM.V4Floor(vec)
    return nil
end

---@param vec Vec4
---@return Vec4
function GLM.V4Trunc(vec)
    return nil
end

---@param vec Vec4
---@return Vec4
function GLM.V4Round(vec)
    return nil
end

---@param vec Vec4
---@return Vec4
function GLM.V4RoundEven(vec)
    return nil
end

---@param vec Vec4
---@return Vec4
function GLM.V4Ceil(vec)
    return nil
end

---@param vec Vec4
---@return Vec4
function GLM.V4Fract(vec)
    return nil
end

---@param vec1 Vec4
---@param vec2 Vec4
---@return Vec4
function GLM.V4Mod(vec1, vec2)
    return nil
end

---@param vec Vec4
---@param float number
---@return Vec4
function GLM.V4ModF(vec, float)
    return nil
end

---@param vec1 Vec4
---@param vec2 Vec4
---@return Vec4
function GLM.V4Min(vec1, vec2)
    return nil
end

---@param vec1 Vec4
---@param vec2 Vec4
---@return Vec4
function GLM.V4Max(vec1, vec2)
    return nil
end

---@param vec Vec4
---@param min Vec4
---@param max Vec4
---@return Vec4
function GLM.V4Clamp(vec, min, max)
    return nil
end

---@param vec Vec4
---@param float number
---@return Vec4
function GLM.V4AddF(vec, float)
    return nil
end

---@param vec Vec4
---@param float number
---@return Vec4
function GLM.V4SubF(vec, float)
    return nil
end

---@param vec Vec4
---@param float number
---@return Vec4
function GLM.V4MulF(vec, float)
    return nil
end

---@param vec Vec4
---@param float number
---@return Vec4
function GLM.V4DivF(vec, float)
    return nil
end

---@param vec1 Vec4
---@param vec2 Vec4
---@return Vec4
function GLM.V4Add(vec1, vec2)
    return nil
end

---@param vec1 Vec4
---@param vec2 Vec4
---@return Vec4
function GLM.V4Sub(vec1, vec2)
    return nil
end

---@param vec1 Vec4
---@param vec2 Vec4
---@return Vec4
function GLM.V4Mul(vec1, vec2)
    return nil
end

---@param vec1 Vec4
---@param vec2 Vec4
---@return Vec4
function GLM.V4Div(vec1, vec2)
    return nil
end

---@param vec1 Vec4
---@param vec2 Vec4
---@return number
function GLM.V4Dot(vec1, vec2)
    return 0
end

---@param vec1 Vec4
---@param vec2 Vec4
---@return Vec4
function GLM.V4Cross(vec1, vec2)
    return nil
end

---@param vec Vec4
---@return Vec4
function GLM.V4Normalize(vec)
    return nil
end

---@param vec Vec4
---@return number
function GLM.V4Length(vec)
    return 0
end

---@param vec1 Vec4
---@param vec2 Vec4
---@return number
function GLM.V4Distance(vec1, vec2)
    return 0
end

---@param a Vec4
---@param b Vec4
---@param t number
---@return Vec4
function GLM.V4Lerp(a, b, t)
    return nil
end

---@param vec1 Vec4
---@param vec2 Vec4
---@return Vec4
function GLM.V4Reflect(vec1, vec2)
    return nil
end

---@param vec1 Vec4
---@param vec2 Vec4
---@param float number
---@return Vec4
function GLM.V4Refract(vec1, vec2, float)
    return nil
end

---@param quat Quat
---@return number
function GLM.Angle(quat)
    return 0
end

---@param quat Quat
---@return Vec3
function GLM.Axis(quat)
    return nil
end

---@param axis Vec3
---@param angle number
---@return Quat
function GLM.AngleAxis(axis, angle)
    return nil
end

---@param mat Mat3
---@param float number
---@return Mat3
function GLM.M3MulF(mat, float)
    return nil
end

---@param mat1 Mat3
---@param mat2 Mat3
---@return Mat3
function GLM.M3Mul(mat1, mat2)
    return nil
end

---@param mat Mat3
---@param vec Vec3
---@return Vec3
function GLM.M3MulV(mat, vec)
    return nil
end

---@param mat Mat3
---@return Mat3
function GLM.M3Transpose(mat)
    return nil
end

---@param mat Mat3
---@return Mat3
function GLM.M3Inverse(mat)
    return nil
end

---@param mat Mat3
---@return number
function GLM.M3Determinant(mat)
    return 0
end

---@param mat Mat4
---@param float number
---@return Mat4
function GLM.M4MulF(mat, float)
    return nil
end

---@param mat1 Mat4
---@param mat2 Mat4
---@return Mat4
function GLM.M4Mul(mat1, mat2)
    return nil
end

---@param mat Mat4
---@param vec Vec4
---@return Vec4
function GLM.M4MulV(mat, vec)
    return nil
end

---@param mat Mat4
---@return Mat4
function GLM.M4Transpose(mat)
    return nil
end

---@param mat Mat4
---@return Mat4
function GLM.M4Inverse(mat)
    return nil
end

---@param mat Mat4
---@return number
function GLM.M4Determinant(mat)
    return 0
end

---@class Key
---@field Any Key
---@field A Key
---@field B Key
---@field C Key
---@field D Key
---@field E Key
---@field F Key
---@field G Key
---@field H Key
---@field I Key
---@field J Key
---@field K Key
---@field L Key
---@field M Key
---@field N Key
---@field O Key
---@field P Key
---@field Q Key
---@field R Key
---@field S Key
---@field T Key
---@field U Key
---@field V Key
---@field W Key
---@field X Key
---@field Y Key
---@field Z Key
---@field Num1 Key
---@field Num2 Key
---@field Num3 Key
---@field Num4 Key
---@field Num5 Key
---@field Num6 Key
---@field Num7 Key
---@field Num8 Key
---@field Num9 Key
---@field Num0 Key
---@field Enter Key
---@field Escape Key
---@field Backspace Key
---@field Tab Key
---@field Space Key
---@field F1 Key
---@field F2 Key
---@field F3 Key
---@field F4 Key
---@field F5 Key
---@field F6 Key
---@field F7 Key
---@field F8 Key
---@field F9 Key
---@field F10 Key
---@field F11 Key
---@field F12 Key
---@field ArrowUp Key
---@field ArrowRight Key
---@field ArrowLeft Key
---@field ArrowDown Key
Key = {}

---@class Mouse
---@field Any Mouse
---@field LMB Mouse
---@field RMB Mouse
Mouse = {}

---@class Input
Input = {}

---@param key Key
---@return boolean
function Input:KeyPressed(key)
    return false
end

---@param key Key
---@return boolean
function Input:KeyHeld(key)
    return false
end

---@param key Key
---@return boolean
function Input:KeyReleased(key)
    return false
end

---@param key Key
---@return boolean
function Input:KeyToggle(key)
    return false
end

---@param button Mouse
---@return boolean
function Input:MousePressed(button)
    return false
end

---@param button Mouse
---@return boolean
function Input:MouseHeld(button)
    return false
end

---@param button Mouse
---@return boolean
function Input:MouseReleased(button)
    return false
end

---@return number
function Input:GetCursorX()
    return 0
end

---@return number
function Input:GetCursorY()
    return 0
end

---@param hidden boolean
---@return nil
function Input:HideCursor(hidden)
    return nil
end

---@return number
function Input:GetDeltaMouseX()
    return 0
end

---@return number
function Input:GetDeltaMouseY()
    return 0
end

---@return boolean
function Input:IsCursorLocked()
    return false
end

---@param locked boolean
---@return nil
function Input:SetCursorLocked(locked)
    return nil
end

---@class ImGui
ImGui = {}

---@param label string
---@param node Node | nil
---@return tuple<boolean, Node | nil>
function ImGui.NodeSlot(label, node)
    return nil
end

---@param label string
---@param component Component | nil
---@param componentType string|nil
---@return tuple<boolean, Component | nil>
function ImGui.ComponentSlot(label, component, componentType)
    return nil
end

---@class tracy
tracy = {}

---@return nil
function tracy.ZoneBegin()
    return nil
end

---@param name string
---@return nil
function tracy.ZoneBeginN(name)
    return nil
end

---@return nil
function tracy.ZoneEnd()
    return nil
end

---@param text string
---@return nil
function tracy.ZoneText(text)
    return nil
end

---@param text string
---@return nil
function tracy.ZoneName(text)
    return nil
end

---@param text string
---@return nil
function tracy.Message(text)
    return nil
end

---@class Ray
---@field pos Vec3
---@field dir Vec3
Ray = {}

---@return number
function Ray:GetLength()
    return 0
end

---@return Vec3
function Ray:GetEndPoint()
    return nil
end

---@param transform Mat4
---@return Ray
function Ray:Transform(transform)
    return nil
end

---@class Plane
---@field normal Vec3
---@field distance number
Plane = {}

---@return Vec3
function Plane:GetOrigin()
    return nil
end

---@param point Vec3
---@return bool
function Plane:IsBeneath(point)
    return nil
end

---@class AABB
---@field center Vec3
---@field extents Vec3
AABB = {}

---@return Vec3
function AABB:GetSize()
    return nil
end

---@return Vec3
function AABB:GetMin()
    return nil
end

---@return Vec3
function AABB:GetMax()
    return nil
end

---@param transform Mat4
---@return AABB
function AABB:Transform(transform)
    return nil
end

---@class Sphere
---@field center Vec3
---@field radius number
Sphere = {}

---@class Frustum
---@field planes table
Frustum = {}

---@param index number
---@return Plane
function Frustum:GetPlane(index)
    return nil
end

---@return Plane
function Frustum:GetLeft()
    return nil
end

---@return Plane
function Frustum:GetRight()
    return nil
end

---@return Plane
function Frustum:GetTop()
    return nil
end

---@return Plane
function Frustum:GetBottom()
    return nil
end

---@return Plane
function Frustum:GetNear()
    return nil
end

---@return Plane
function Frustum:GetFar()
    return nil
end

---@class RayHit
---@field point Vec3
---@field normal Vec3
---@field distance number
---@field didHit bool
RayHit = {}

---@class Intersection
Intersection = {}

---@param ray Ray
---@param plane Plane
---@return RayHit
function Intersection.RaycastPlane(ray, plane)
    return nil
end

---@param ray Ray
---@param aabb AABB
---@return RayHit
function Intersection.RaycastAABB(ray, aabb)
    return nil
end

---@param ray Ray
---@param obb OBB
---@return RayHit
function Intersection.RaycastOBB(ray, obb)
    return nil
end

---@param ray Ray
---@param sphere Sphere
---@return RayHit
function Intersection.RaycastSphere(ray, sphere)
    return nil
end

---@param ray Ray
---@param frustum Frustum
---@return RayHit
function Intersection.RaycastFrustum(ray, frustum)
    return nil
end

---@param aabb AABB
---@param point Vec3
---@return bool
function Intersection.AABBContains(aabb, point)
    return nil
end

---@param obb OBB
---@param point Vec3
---@return bool
function Intersection.OBBContains(obb, point)
    return nil
end

---@param sphere Sphere
---@param point Vec3
---@return bool
function Intersection.SphereContains(sphere, point)
    return nil
end

---@param frustum Frustum
---@param point Vec3
---@return bool
function Intersection.FrustumContains(frustum, point)
    return nil
end

---@param aabb AABB
---@param plane Plane
---@return IntersectType
function Intersection.AABBIntersectsPlane(aabb, plane)
    return nil
end

---@param aabb1 AABB
---@param aabb2 AABB
---@return IntersectType
function Intersection.AABBIntersectsAABB(aabb1, aabb2)
    return nil
end

---@param aabb AABB
---@param obb OBB
---@return IntersectType
function Intersection.AABBIntersectsOBB(aabb, obb)
    return nil
end

---@param aabb AABB
---@param sphere Sphere
---@return IntersectType
function Intersection.AABBIntersectsSphere(aabb, sphere)
    return nil
end

---@param aabb AABB
---@param frustum Frustum
---@return IntersectType
function Intersection.AABBIntersectsFrustum(aabb, frustum)
    return nil
end

---@param obb OBB
---@param plane Plane
---@return IntersectType
function Intersection.OBBIntersectsPlane(obb, plane)
    return nil
end

---@param obb OBB
---@param aabb AABB
---@return IntersectType
function Intersection.OBBIntersectsAABB(obb, aabb)
    return nil
end

---@param obb1 OBB
---@param obb2 OBB
---@return IntersectType
function Intersection.OBBIntersectsOBB(obb1, obb2)
    return nil
end

---@param obb OBB
---@param sphere Sphere
---@return IntersectType
function Intersection.OBBIntersectsSphere(obb, sphere)
    return nil
end

---@param obb OBB
---@param frustum Frustum
---@return IntersectType
function Intersection.OBBIntersectsFrustum(obb, frustum)
    return nil
end

---@param sphere Sphere
---@param plane Plane
---@return IntersectType
function Intersection.SphereIntersectsPlane(sphere, plane)
    return nil
end

---@param sphere Sphere
---@param aabb AABB
---@return IntersectType
function Intersection.SphereIntersectsAABB(sphere, aabb)
    return nil
end

---@param sphere Sphere
---@param obb OBB
---@return IntersectType
function Intersection.SphereIntersectsOBB(sphere, obb)
    return nil
end

---@param sphere1 Sphere
---@param sphere2 Sphere
---@return IntersectType
function Intersection.SphereIntersectsSphere(sphere1, sphere2)
    return nil
end

---@param sphere Sphere
---@param frustum Frustum
---@return IntersectType
function Intersection.SphereIntersectsFrustum(sphere, frustum)
    return nil
end

---@param frustum Frustum
---@param plane Plane
---@return IntersectType
function Intersection.FrustumIntersectsPlane(frustum, plane)
    return nil
end

---@param frustum Frustum
---@param aabb AABB
---@return IntersectType
function Intersection.FrustumIntersectsAABB(frustum, aabb)
    return nil
end

---@param frustum Frustum
---@param obb OBB
---@return IntersectType
function Intersection.FrustumIntersectsOBB(frustum, obb)
    return nil
end

---@param frustum Frustum
---@param sphere Sphere
---@return IntersectType
function Intersection.FrustumIntersectsSphere(frustum, sphere)
    return nil
end

---@param frustum1 Frustum
---@param frustum2 Frustum
---@return IntersectType
function Intersection.FrustumIntersectsFrustum(frustum1, frustum2)
    return nil
end

---@class DebugDraw
DebugDraw = {}

---@param ray Ray
---@param color Vec4|nil
---@param depth bool|nil
function DebugDraw.DrawRay(ray, color, depth)
end

---@param start Vec3
---@param end Vec3
---@param color Vec4|nil
---@param depth bool|nil
function DebugDraw.DrawLine(start, end, color, depth)
end

---@param p1 Vec3
---@param p2 Vec3
---@param p3 Vec3
---@param color Vec4|nil
---@param depth bool|nil
---@param wire bool|nil
function DebugDraw.DrawTri(p1, p2, p3, color, depth, wire)
end

---@param center Vec3
---@param up Vec3
---@param right Vec3
---@param color Vec4|nil
---@param depth bool|nil
---@param wire bool|nil
function DebugDraw.DrawQuad(center, up, right, color, depth, wire)
end

---@param p1 Vec3
---@param d Vec3
---@param p2 Vec3
---@param color Vec4|nil
---@param segments int|nil
---@param depth bool|nil
function DebugDraw.DrawCurveQuadratic(p1, d, p2, color, segments, depth)
end

---@param p1 Vec3
---@param d1 Vec3
---@param d2 Vec3
---@param p2 Vec3
---@param color Vec4|nil
---@param segments int|nil
---@param depth bool|nil
function DebugDraw.DrawCurveCubic(p1, d1, d2, p2, color, segments, depth)
end

---@param aabb AABB
---@param color Vec4|nil
---@param depth bool|nil
---@param wire bool|nil
function DebugDraw.DrawAABB(aabb, color, depth, wire)
end

---@param obb OBB
---@param color Vec4|nil
---@param depth bool|nil
---@param wire bool|nil
function DebugDraw.DrawOBB(obb, color, depth, wire)
end

---@param sphere Sphere
---@param color Vec4|nil
---@param subdivisions int|nil
---@param depth bool|nil
function DebugDraw.DrawSphere(sphere, color, subdivisions, depth)
end

---@param center Vec3
---@param normal Vec3
---@param radius float
---@param color Vec4|nil
---@param segments int|nil
---@param depth bool|nil
---@param wire bool|nil
function DebugDraw.DrawCircle(center, normal, radius, color, segments, depth, wire)
end

---@param frustum Frustum
---@param color Vec4|nil
---@param depth bool|nil
---@param wire bool|nil
function DebugDraw.DrawFrustum(frustum, color, depth, wire)
end

---@param icon number
---@param position Vec3
---@param size Vec2
---@param color Vec4|nil
---@param depth bool|nil
function DebugDraw.DrawIcon(icon, position, size, color, depth)
end

---@class SceneObjectID
---@field nodeID integer
---@field componentID integer
SceneObjectID = {}

---@class SerializationContext
SerializationContext = {}

---@param nodeID integer
---@param node Node
function SerializationContext:RegisterNode(nodeID, node)
end

---@param nodeID integer
---@param componentID integer
---@param component Component
function SerializationContext:RegisterComponent(nodeID, componentID, component)
end

---@param nodeID integer
---@return Node | nil
function SerializationContext:FindNode(nodeID)
    return nil
end

---@param nodeID integer
---@param componentID integer
---@return Component | nil
function SerializationContext:FindComponent(nodeID, componentID)
    return nil
end

function SerializationContext:ResolveAllReferences()
end

---@class SceneReferenceNode
SceneReferenceNode = {}

---@param target Node | nil
function SceneReferenceNode:SetTarget(target)
end

---@return Node | nil
function SceneReferenceNode:GetTarget()
    return nil
end

---@param id SceneObjectID
function SceneReferenceNode:SetSerializedID(id)
end

---@return SceneObjectID
function SceneReferenceNode:GetSerializedID()
    return nil
end

---@param context SerializationContext
function SceneReferenceNode:ResolveReferences(context)
end

---@class SceneReferenceComponent
SceneReferenceComponent = {}

---@param target Component | nil
function SceneReferenceComponent:SetTarget(target)
end

---@return Component | nil
function SceneReferenceComponent:GetTarget()
    return nil
end

---@param id SceneObjectID
function SceneReferenceComponent:SetSerializedID(id)
end

---@return SceneObjectID
function SceneReferenceComponent:GetSerializedID()
    return nil
end

---@param context SerializationContext
function SceneReferenceComponent:ResolveReferences(context)
end

---@class Scene
Scene = {}

---@return string
function Scene:GetName()
    return ""
end

---@param node Node
function Scene:RemoveNode(node)
end

---@param id integer
---@return Node | nil
function Scene:FindNodeById(id)
    return nil
end

---@param ray Ray
---@param maxLength number
---@return tuple<Node, RayHit>
function Scene:RaycastNode(ray, maxLength)
    return nil
end

---@param ray Ray
---@param maxLength number
---@return Node[]
function Scene:RaycastNodes(ray, maxLength)
    return nil
end

---@class SceneManager
SceneManager = {}

---@param scenePath string
function SceneManager:LoadScene(scenePath)
end

---@param scenePath string
---@return Scene
function SceneManager:LoadFromFile(scenePath)
    return nil
end

---@param scenePath string
function SceneManager:UnloadScene(scenePath)
end

---@param scene Scene
function SceneManager:ActivateScene(scene)
end

---@param scene Scene
function SceneManager:DeactivateScene(scene)
end

---@param sceneName string
---@return Scene
function SceneManager:GetScene(sceneName)
    return nil
end

---@return Scene[]
function SceneManager:GetActiveScenes()
    return nil
end

---@class Component
Component = {}

---@return string
function Component:GetTypeName()
    return ""
end

---@return integer
function Component:GetID()
    return nil
end

---@return Node | nil
function Component:GetOwner()
    return nil
end

---@class Camera
Camera = {}

---@param direction Vec3
---@param deltaTime number
function Camera:Move(direction, deltaTime)
end

---@param xOffset number
---@param yOffset number
---@param up Vec3
---@param constrainPitch boolean
function Camera:Rotate(xOffset, yOffset, up, constrainPitch)
end

---@return Vec3
function Camera:GetPosition()
    return nil
end

---@return Vec3
function Camera:GetForward()
    return nil
end

---@return Vec3
function Camera:GetRight()
    return nil
end

---@return Vec3
function Camera:GetUp()
    return nil
end

---@return Mat4
function Camera:GetViewMatrix()
    return nil
end

---@return Mat4
function Camera:GetProjectionMatrix()
    return nil
end

---@return number
function Camera:GetFOV()
    return 0
end

---@return number
function Camera:GetAspect()
    return 0
end

---@return Vec2
function Camera:GetPlanes()
    return nil
end

---@param position Vec3
function Camera:SetPosition(position)
end

---@param fov number
function Camera:SetFOV(fov)
end

---@param yaw number
---@param pitch number
function Camera:SetOrientationYawPitch(yaw, pitch)
end

---@param forward Vec3
---@param up Vec3
function Camera:SetOrientationVectors(forward, up)
end

---@param orientation Quat
function Camera:SetOrientationQuaternion(orientation)
end

---@class CameraComponent
CameraComponent = {}

---@return Camera
function CameraComponent:GetCamera()
    return nil
end

---@return DrawLayer
function CameraComponent:GetDrawLayerMask()
    return nil
end

---@return integer
function CameraComponent:GetPriority()
    return nil
end

---@param priority integer
function CameraComponent:SetPriority(priority)
end

---@return Vec2i
function CameraComponent:GetResolution()
    return nil
end

---@param resolution Vec2i
function CameraComponent:SetResolution(resolution)
end

---@return boolean
function CameraComponent:IsAutoRenderEnabled()
    return false
end

---@param enabled boolean
function CameraComponent:SetAutoRender(enabled)
end

function CameraComponent:TriggerRender()
end

---@return integer
function CameraComponent:GetTargetIndex()
    return nil
end

---@param renderTarget integer
function CameraComponent:SetTargetIndex(renderTarget)
end

---@return integer
function CameraComponent:GetTextureIndex()
    return nil
end

---@param textureIndex integer
function CameraComponent:SetTextureIndex(textureIndex)
end

---@param aspect number
function CameraComponent:SetAspect(aspect)
end

---@param nearPlane number
---@param farPlane number
function CameraComponent:SetPlanes(nearPlane, farPlane)
end

---@param viewPosition Vec2
---@return Ray
function CameraComponent:GetViewRay(viewPosition)
    return nil
end

---@param minMax Vec4
---@return Frustum
function CameraComponent:ViewRectToWorldTile(minMax)
    return nil
end

---@param effect string
function CameraComponent:AddEffect(effect)
end

---@param effect string
function CameraComponent:RemoveEffect(effect)
end

---@param effect string
---@param amount number
function CameraComponent:SetEffectAmount(effect, amount)
end

---@class HealthComponent
HealthComponent = {}

---@return float
function HealthComponent:GetHealth()
    return nil
end

---@return float
function HealthComponent:GetMaxHealth()
    return nil
end

---@param amount number
function HealthComponent:TakeDamage(amount)
end

---@param amount number
function HealthComponent:Heal(amount)
end

---@param amount number
function HealthComponent:SetHealth(amount)
end

---@param amount number
function HealthComponent:SetMaxHealth(amount)
end

---@param amount number
function HealthComponent:TakeDamageHullIntergrity(amount)
end

---@class PlayerComponent
PlayerComponent = {}

---@return PlayerBehaviour
function PlayerComponent:GetPlayerBehaviour()
    return nil
end

---@class PlayerBehaviour
PlayerBehaviour = {}

---@return Node
function PlayerBehaviour:GetPlayerNode()
    return nil
end

---@return float
function PlayerBehaviour:GetMaxHealth()
    return nil
end

---@return float
function PlayerBehaviour:GetHullIntegrity()
    return nil
end

---@param resistance number
function PlayerBehaviour:SetHullIntegrity(resistance)
end

---@param amount number
function PlayerBehaviour:IncreaseHullIntegrity(amount)
end

---@return float
function PlayerBehaviour:GetHeatResistance()
    return nil
end

---@return float
function PlayerBehaviour:GetHeatLevel()
    return nil
end

---@param amount number
function PlayerBehaviour:IncreaseHeatLevel(amount)
end

---@param heat number
function PlayerBehaviour:SetHeatLevel(heat)
end

---@param resistance number
function PlayerBehaviour:SetHeatResistance(resistance)
end

---@return float
function PlayerBehaviour:GetFreezeResistance()
    return nil
end

---@return float
function PlayerBehaviour:GetFreezeLevel()
    return nil
end

---@param amount number
function PlayerBehaviour:IncreaseFreezeLevel(amount)
end

---@param amount number
---@return FreezeResistance
function PlayerBehaviour:SetFreezeLevel(amount)
    return nil
end

---@param amount number
---@return FreezeTimer
function PlayerBehaviour:SetFreezeTimer(amount)
    return nil
end

---@return float
function PlayerBehaviour:GetFreezeTimer()
    return nil
end

---@return ItemRegistry
function PlayerBehaviour:GetItemRegistry()
    return nil
end

---@param inventory InventoryType
---@param itemId ItemId
---@param count number
---@return number
function PlayerBehaviour:AddItem(inventory, itemId, count)
    return 0
end

---@param inventory InventoryType
---@param itemId ItemId
---@param count number
---@return boolean
function PlayerBehaviour:RemoveItem(inventory, itemId, count)
    return false
end

---@param inventory InventoryType
---@param itemId ItemId
---@return number
function PlayerBehaviour:CountItem(inventory, itemId)
    return 0
end

---@param inventory InvetoryType
---@return number
function PlayerBehaviour:CountAllItems(inventory)
    return 0
end

---@return float
function PlayerBehaviour:GetPressureResistance()
    return nil
end

---@param amount number
function PlayerBehaviour:SetPressureResistance(amount)
end

---@return float
function PlayerBehaviour:GetPressureLevel()
    return nil
end

---@param amount number
function PlayerBehaviour:SetPressureLevel(amount)
end

---@param amount number
function PlayerBehaviour:IncreasePressureLevel(amount)
end

---@param amount number
function PlayerBehaviour:SetDroneInventorySize(amount)
end

---@return float
function PlayerBehaviour:GetDroneInventorySize()
    return nil
end

---@param amount number
function PlayerBehaviour:SetDroneMaxSpeed(amount)
end

---@return float
function PlayerBehaviour:GetDroneMaxSpeed()
    return nil
end

---@param amount number
function PlayerBehaviour:SetDroneMaxRange(amount)
end

---@return float
function PlayerBehaviour:GetDroneMaxRange()
    return nil
end

function PlayerBehaviour:ClearDroneInventory()
end

---@return number
function PlayerBehaviour:TransferDroneInventoryToPlayer()
    return 0
end

---@class ItemRegistry
ItemRegistry = {}

---@param name string
---@return ItemId
function ItemRegistry:Find(name)
    return nil
end

---@class HazardComponent
HazardComponent = {}

---@return float
function HazardComponent:GetDamage()
    return nil
end

---@return float
function HazardComponent:GetDirection()
    return nil
end

---@param damage number
function HazardComponent:SetDamage(damage)
end

---@param direction Vec3
function HazardComponent:SetDirection(direction)
end

---@return int
function HazardComponent:GetZone()
    return nil
end

---@class PhysicsComponent
PhysicsComponent = {}

---@return string
function PhysicsComponent:GetTypeName()
    return ""
end

---@param halfExtents Vec3
---@param offset Vec3
function PhysicsComponent:SetBoxCollider(halfExtents, offset)
end

---@param radius number
---@param offset Vec3
function PhysicsComponent:SetSphereCollider(radius, offset)
end

---@param halfHeight number
---@param radius number
---@param offset Vec3
function PhysicsComponent:SetCapsuleCollider(halfHeight, radius, offset)
end

---@param meshGuid GUID
---@param offset Vec3
function PhysicsComponent:SetMeshCollider(meshGuid, offset)
end

---@param meshGuid GUID
---@param edgeRadius number
---@param offset Vec3
function PhysicsComponent:SetConvexHullCollider(meshGuid, edgeRadius, offset)
end

---@param halfHeight number
---@param radius number
---@param offset Vec3
function PhysicsComponent:SetPlayerCollider(halfHeight, radius, offset)
end

---@param motionType MotionType
function PhysicsComponent:SetMotionType(motionType)
end

---@param objectLayer Layers
function PhysicsComponent:SetObjectLayer(objectLayer)
end

---@param active boolean
function PhysicsComponent:SetActive(active)
end

function PhysicsComponent:RemoveCollider()
end

---@param velocity Vec3
function PhysicsComponent:SetVelocity(velocity)
end

---@return Vec3
function PhysicsComponent:GetVelocity()
    return nil
end

---@param velocity Vec3
function PhysicsComponent:SetPlayerVelocity(velocity)
end

---@return Vec3
function PhysicsComponent:GetPlayerVelocity()
    return nil
end

---@param gravityFactor number
function PhysicsComponent:SetGravityFactor(gravityFactor)
end

---@return float
function PhysicsComponent:GetGravityFactor()
    return nil
end

---@param velocity Vec3
function PhysicsComponent:AddVelocity(velocity)
end

---@param force Vec3
function PhysicsComponent:AddForce(force)
end

---@class TextComponent
TextComponent = {}

---@return string
function TextComponent:GetTypeName()
    return ""
end

---@param text string
function TextComponent:SetText(text)
end

---@param guid GUID
function TextComponent:SetFontGUID(guid)
end

---@param color Vec4
function TextComponent:SetColorVec(color)
end

---@param r float
---@param g float
---@param b float
---@param a float
function TextComponent:SetColor(r, g, b, a)
end

---@param emSize float
function TextComponent:SetSize(emSize)
end

---@class AudioPlayerComponent
AudioPlayerComponent = {}

function AudioPlayerComponent:Play()
end

function AudioPlayerComponent:Pause()
end

function AudioPlayerComponent:Resume()
end

function AudioPlayerComponent:Stop()
end

---@return bool
function AudioPlayerComponent:IsPlaying()
    return nil
end

---@param Seconds float
function AudioPlayerComponent:SetStartTimeSeconds(Seconds)
end

---@param volume float
function AudioPlayerComponent:SetVolumeDb(volume)
end

---@param pitch float
function AudioPlayerComponent:SetPitch(pitch)
end

---@param islooping bool
function AudioPlayerComponent:SetLooping(islooping)
end

---@return float
function AudioPlayerComponent:GetStartTimeSeconds()
    return nil
end

---@return float
function AudioPlayerComponent:GetVolumeDb()
    return nil
end

---@return float
function AudioPlayerComponent:GetPitch()
    return nil
end

---@return bool
function AudioPlayerComponent:IsLooping()
    return nil
end

---@return float
function AudioPlayerComponent:GetStereoPan()
    return nil
end

---@class LightComponent
LightComponent = {}

---@return Vec3
function LightComponent:GetColor()
    return nil
end

---@param color Vec3
function LightComponent:SetColor(color)
end

---@return float
function LightComponent:GetIntensity()
    return nil
end

---@param intensity number
function LightComponent:SetIntensity(intensity)
end

---@return float
function LightComponent:GetRange()
    return nil
end

---@param range number
function LightComponent:SetRange(range)
end

---@return float
function LightComponent:GetInnerAngle()
    return nil
end

---@param innerAngle number
function LightComponent:SetInnerAngle(innerAngle)
end

---@return float
function LightComponent:GetOuterAngle()
    return nil
end

---@param outerAngle number
function LightComponent:SetOuterAngle(outerAngle)
end

---@param active boolean
function LightComponent:SetActiveSelf(active)
end

---@return boolean
function LightComponent:IsActive()
    return false
end

---@class PauseBehaviour
PauseBehaviour = {}

---@param enable boolean
function PauseBehaviour:EnablePausing(enable)
end

---@return boolean
function PauseBehaviour:IsPaused()
    return false
end

---@param paused boolean
function PauseBehaviour:SetPaused(paused)
end

---@class AudioBehaviour
AudioBehaviour = {}

---@class AudioEmitterComponent
AudioEmitterComponent = {}

function AudioEmitterComponent:Play()
end

function AudioEmitterComponent:Pause()
end

function AudioEmitterComponent:Resume()
end

function AudioEmitterComponent:Stop()
end

---@return bool
function AudioEmitterComponent:IsPlaying()
    return nil
end

---@param startTime double
function AudioEmitterComponent:SetStartTimeSeconds(startTime)
end

---@param volume float
function AudioEmitterComponent:SetVolumeDb(volume)
end

---@param pitch float
function AudioEmitterComponent:SetPitch(pitch)
end

---@param isLooping bool
function AudioEmitterComponent:SetLooping(isLooping)
end

function AudioEmitterComponent:SetMinMaxDistance()
end

---@param daliaAttenuationCurve daliaAttenuationCurve
function AudioEmitterComponent:SetAttenuationCurve(daliaAttenuationCurve)
end

---@return double
function AudioEmitterComponent:GetStartTimeSeconds()
    return nil
end

---@return float
function AudioEmitterComponent:GetVolumeDb()
    return nil
end

---@return float
function AudioEmitterComponent:GetPitch()
    return nil
end

---@return bool
function AudioEmitterComponent:IsLooping()
    return nil
end

---@return float
function AudioEmitterComponent:GetMinDistance()
    return nil
end

---@return float
function AudioEmitterComponent:GetMaxDistance()
    return nil
end

---@return daliaAttenuationCurve
function AudioEmitterComponent:GetAttenuationCurve()
    return nil
end

---@class MeshComponent
MeshComponent = {}

---@return string
function MeshComponent:GetTypeName()
    return ""
end

---@param guid GUID
function MeshComponent:SetMeshGUID(guid)
end

---@return GUID
function MeshComponent:GetMeshGUID()
    return nil
end

---@param guid GUID
function MeshComponent:SetTextureGUID(guid)
end

---@return GUID
function MeshComponent:GetTextureGUID()
    return nil
end

---@param guid GUID
function MeshComponent:SetVSGUID(guid)
end

---@return GUID
function MeshComponent:GetVSGUID()
    return nil
end

---@param guid GUID
function MeshComponent:SetTCSGUID(guid)
end

---@return GUID
function MeshComponent:GetTCSGUID()
    return nil
end

---@param guid GUID
function MeshComponent:SetTESGUID(guid)
end

---@return GUID
function MeshComponent:GetTESGUID()
    return nil
end

---@param guid GUID
function MeshComponent:SetGSGUID(guid)
end

---@return GUID
function MeshComponent:GetGSGUID()
    return nil
end

---@param guid GUID
function MeshComponent:SetFSGUID(guid)
end

---@return GUID
function MeshComponent:GetFSGUID()
    return nil
end

---@return boolean
function MeshComponent:HasBoundsOverride()
    return false
end

---@return NodeBounds
function MeshComponent:GetBounds()
    return nil
end

---@param active boolean
function MeshComponent:SetActiveSelf(active)
end

---@return boolean
function MeshComponent:IsActive()
    return false
end

---@param camera CameraComponent
---@param displayName string
function MeshComponent:ShowCamera(camera, displayName)
end

function MeshComponent:StopShowingCamera()
end

---@class InteractableComponent
InteractableComponent = {}

---@param interactingNode Node
function InteractableComponent:Interact(interactingNode)
end

---@param active boolean
function InteractableComponent:SetActiveSelf(active)
end

---@return boolean
function InteractableComponent:IsActive()
    return false
end

---@class LadderComponent
LadderComponent = {}

function LadderComponent:BeginTransition()
end

---@class CollectibleTypeComponent
CollectibleTypeComponent = {}

---@return string
function CollectibleTypeComponent:GetCollectibleType()
    return ""
end

---@param collectibleType string
function CollectibleTypeComponent:SetCollectibleType(collectibleType)
end

---@return ItemId
function CollectibleTypeComponent:GetItemId()
    return nil
end

---@param itemId ItemId
function CollectibleTypeComponent:SetItemId(itemId)
end

---@return integer
function CollectibleTypeComponent:GetAmount()
    return nil
end

---@param amount integer
function CollectibleTypeComponent:SetAmount(amount)
end

---@class ScriptComponent
ScriptComponent = {}

---@return string
function ScriptComponent:GetScriptPath()
    return ""
end

---@param active boolean
function ScriptComponent:SetActiveSelf(active)
end

---@param func string
---@param args ...
---@return protected_function_result
function ScriptComponent:Call(func, args)
    return nil
end

---@return table
function ScriptComponent:GetEnvironment()
    return nil
end

---@class ParticleEmitterComponent
ParticleEmitterComponent = {}

function ParticleEmitterComponent:Play()
end

function ParticleEmitterComponent:Pause()
end

---@param clearParticles boolean?
function ParticleEmitterComponent:Stop(clearParticles)
end

---@param count integer
function ParticleEmitterComponent:Emit(count)
end

---@param playing boolean
function ParticleEmitterComponent:SetPlaying(playing)
end

---@return boolean
function ParticleEmitterComponent:IsPlaying()
    return false
end

---@return boolean
function ParticleEmitterComponent:IsPaused()
    return false
end

---@return ParticleDirectionMode
function ParticleEmitterComponent:GetDirectionMode()
    return nil
end

---@param point Vec3
function ParticleEmitterComponent:SetTargetPoint(point)
end

---@param min number
---@param max number
function ParticleEmitterComponent:SetLifetimeRange(min, max)
end

---@param matrix Mat4
function ParticleEmitterComponent:SetTargetWorldMatrix(matrix)
end

---@class PodComponent
PodComponent = {}

---@return string
function PodComponent:GetTargetSceneName()
    return ""
end

---@return Node
function PodComponent:GetPlayerNode()
    return nil
end

---@return Node
function PodComponent:GetDroneNode()
    return nil
end

---@return Node
function PodComponent:GetOwner()
    return nil
end

function PodComponent:OnTransitionFromThisPod()
end

---@param drone Node
function PodComponent:TriggerDeath(drone)
end

function PodComponent:TriggerRespawn()
end

---@return boolean
function PodComponent:IsLeaving()
    return false
end

---@param active boolean
function PodComponent:SetActiveSelf(active)
end

---@return boolean
function PodComponent:IsActive()
    return false
end

---@class UIElementComponent
UIElementComponent = {}

---@return vec2
function UIElementComponent:GetSize()
    return nil
end

---@param size ImVec2
function UIElementComponent:SetSize(size)
end

---@return vec2
function UIElementComponent:GetScale()
    return nil
end

---@param scale ImVec2
function UIElementComponent:SetScale(scale)
end

function UIElementComponent:CropImage()
end

---@class UIQuitComponent
UIQuitComponent = {}

function UIQuitComponent:Quit()
end

---@class UIButtonComponent
UIButtonComponent = {}

---@return bool
function UIButtonComponent:UpdateInteraction()
    return nil
end

---@class PodBehaviour
PodBehaviour = {}

---@param p_sceneName string
---@return PodComponent
function PodBehaviour:GetPodInScene(p_sceneName)
    return nil
end

---@return bool
function PodBehaviour:IsTransitioningToBoat()
    return nil
end

---@param value bool
function PodBehaviour:SetTransitioningToBoat(value)
end

---@return float
function PodBehaviour:GetTransitionTime()
    return nil
end

---@return float
function PodBehaviour:GetTransitionTimer()
    return nil
end

---@class Octree
Octree = {}

---@param node Node
function Octree:AddNode(node)
end

---@param node Node
function Octree:RemoveNode(node)
end

---@param frustum Frustum
---@return Node[]
function Octree:GetNodesFromCulling(frustum)
    return nil
end

---@param frustum Frustum
---@return Node[]
function Octree:GetNodesFullyInFrustum(frustum)
    return nil
end

---@param ray Ray
---@param maxLength number
---@return tuple<Node, RayHit>
function Octree:GetNodeFromRaycast(ray, maxLength)
    return nil
end

---@param ray Ray
---@param maxLength number
---@return Node[]
function Octree:GetNodesFromRaycast(ray, maxLength)
    return nil
end

---@param obb OBB
---@return Node[]
function Octree:GetNodesFromOBB(obb)
    return nil
end

---@return string
function Octree:ToGraphviz()
    return ""
end

---@return string
function Octree:ToGraphvizTree()
    return ""
end

