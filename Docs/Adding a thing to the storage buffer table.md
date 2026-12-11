# Adding a storage buffer

Storage buffers have been changed set up so that it's easier to add new data types. The complexity comes from the places where changes need to be made, but the changes themselves are quite simple to do. To demonstrate this, this document describes the process of adding a new storage buffer entry for `Thing`.

## Parts

tl;dr, these are the parts the document describes in order of how the data flows:

1. An element **type**, looking the same in C++ and Slang
2. A vector of them in `PreparedFrame`
3. Prepare fills it
4. `FrameStorage` writes it to a `PerFrameArray`
5. The `ViewBuffer` tells shaders where it is
6. Shaders read it with `LoadElement`

If each draw reads its own entry (as materials do), the draw also has to say which one: a field on the draw and in the push constants (see [Per-draw data](#per-draw-data)).

## 1. Element type

The element type as defined in the scene by the editor. It gets defined in `include/Common/RenderData.hpp` like so:

```cpp
/// @brief One thing as the shaders see it (Modules/Thing.md.slang)
struct ThingData
{
    glm::vec4 positionAndRadius{};
    glm::vec4 color{ 1.0f };
};

// must match the shaders' ThingData
static_assert(sizeof(ThingData) == 32);
```

The C++ and Slang layouts must match byte for byte. `vec4`s and a size that is a multiple of 16 avoid padding surprises.
The type must be *trivially copyable*, meaning no `std::vector`, `std::string` etc. Values must be copiable byte-for-byte.

## 2. Frame data

The data for the prepared frame to hold. Easiest is if it's copied into the `RenderWorld` directly and then copied in Prepare. RenderWorld is created in `Engine::Render`, so copy the scene's `Thing`s there (see how lights do it today).

Inside `include/Graphics/Render/PreparedFrame.hpp`, in `struct PreparedFrame`:

```cpp
std::vector<Common::ThingData> things; ///< this frame's things
```

## 3. Fill it

Copy the data over from the `RenderWorld` to `PreparedFrame`. Go to `src/Graphics/Vulkan/Frame/Prepare.cpp`, and in `Prepare`:

```cpp
frame.things = world.things; // or built from whatever the scene sends if we don't want to force alignment of scene data
```

## 4. Storage buffer

Storage buffers for the scene pass live in `FrameStorage`, which `DrawPass` has one of. Every time `DrawPass` calls `BeginFrame` it also calls `FrameStorage::Write`, which writes all the data that is held in `PreparedFrame` to their respective buffers. Each buffer is its own named,
typed `PerFrameArray` to make the compiler catch when writing the wrong data into a buffer.

To add a `Thing` you'd go into `FrameStorage.hpp` and change/add to the following fields: `PerFrameArray`, `Indices`, constructor init list and `Write` 

First, add a `PerFrameArray` as a member variable in `FrameStorage`.

```cpp
PerFrameArray<Common::ThingData> m_things;
```

The shaders also need to know where to find a Thing in the storage buffer table, so next add to `FrameStorage::Indices`:

```cpp
std::uint32_t things {0};     ///< storage buffer index of things
std::uint32_t thingCount {0}; ///< number of things
```

Add the member variable to `FrameStorage`'s constructor's init list. Important to add in the order the members are declared:

```cpp
explicit FrameStorage(PerFrameBuffers& buffers)
:
m_lights(buffers),
m_materials(buffers),
m_things(buffers)
{
}
```

Have `Write` fill in the indices:

```cpp
.lights     = m_lights.Write(frameSlot, frame.lights),
.lightCount = static_cast<std::uint32_t>(frame.lights.size()),
.materials = m_materials.Write(frameSlot, frame.materials),
.things     = m_things.Write(frameSlot, frame.things), // where things go
.thingCount = static_cast<std::uint32_t>(frame.things.size()) // how many things there are
```

`Write` returns the table index that shaders read this frame's copy of things with. When the frame holds another type than the one the
GPU reads (say, the scene's type holds a texture GUID that the shaders need as a table index), the *converting
overload* turns each element into the appropriate GPU type. For example, if the frame holds a `Thing`, but the shaders need a `ThingGpu`, we'd declare `PerFrameArray<ThingGpu> m_things` and pass a function that converts `Thing` to `ThingGpu`, like so:

```cpp
.things = m_things.Write(frameSlot, frame.things, ToThingGpu)
```

Only the buffers that scene shaders read belong in `FrameStorage`; a pass with its own shaders, like TextPass, keeps its own.

## 5. Point the shaders at it

The data in the shaders need to match the data that are fed to the `FrameStorage`. Easiest is if the data in RenderData is just aligned by default, but `Write` in 4. makes that kind of optional.

Still, the indices and count need to be the same everywhere:
`include/Common/RenderData.hpp`, in `ViewBuffer`, and the same fields in `Assets/Shader/Modules/View.md.slang`:

```cpp
std::uint32_t thingBuffer{ 0 }; ///< storage buffer table index of this frame's things
std::uint32_t thingCount{ 0 };
```

The `ViewBuffer` is a uniform buffer that only changes per-camera. We can add new fields to it, but make sure to keep its size aligned to 16 bytes and update its
`static_assert`. Then fill the fields where DrawPass writes the uniforms, from the `storage` indices that `FrameStorage::Write` returned:

```cpp
.thingBuffer = storage.things,
.thingCount = storage.thingCount
```

## 6. Read it in a shader

Define a module for `Thing`. Optional, but good practice if we want to use Thing in more than one place.
`Assets/Shader/Modules/Thing.md.slang`

```slang
#language slang 2026

module thing;


// must match C++ Thing, or the converted ThingGpu type
public struct ThingData
{
    float4 positionAndRadius;
    float4 color;
};
```

Then, in any shader that draws scene objects:

```slang
import "Modules/View.md.slang"; // camera
import "Modules/GpuBuffers.md.slang"; // storage buffers
import "Modules/Thing.md.slang"; // thing

...
for (uint i = 0; i < camera.thingCount; i++)
{
    ThingData thing = LoadElement<ThingData>(camera.thingBuffer, i);
    ...
    // use thing for thing stuff
}
```

## Per-draw data

When each draw reads its own entry, as materials do, the draw also needs to say which one is being used:

1. A field on `Render::DrawItem`: `std::uint32_t thing = 0;`
2. Prepare sets it when it adds the draw
3. A field in `PushConstantData` and in `Modules/PushConstants.md.slang`, which DrawPass's `push` fills from the item
4. The shader reads `LoadElement<ThingData>(camera.thingBuffer, pc.thing)`

Push constants are limited to a 128 bytes guarantee on all systems. If we start to run out of space in the push constants for indices, we should start looking at moving the world matrix out. If we still run out of space, we'll move per-draw data into a storage buffer of its own (one record per draw) and push only the draw's index. This will be good when/if we want to do mesh instancing.

## When nothing is written

An empty vector writes nothing, and `Write` returns 0: the zero buffer, which reads as all zeros. Loop on a count
rather than assume an element exists, or always write a default entry 0, as materials do. This is should be safe in most cases, as long as we guarantee that 0 is always the zero buffer and everyother index has valid indices.
