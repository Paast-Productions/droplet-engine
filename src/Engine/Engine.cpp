#include "Engine.hpp"

#include <tracy/public/tracy/Tracy.hpp>
#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/IssueReporting.h>
#include <algorithm>
#include <cstddef>
#include <ranges>
#include <SceneSystem/Items/BaseItems.hpp>

#include <SceneSystem/ComponentRegistry.hpp>
#include <SceneSystem/BehaviourRegistry.hpp>
#include <SceneSystem/Behaviours/ScriptBehaviour.hpp>
#include <RegisterGame.hpp>
#include <RegisterEngine.hpp>
#include <Time.hpp>
#include <Resource/IO/AudioFormat.hpp>
#include <SceneSystem/Components/MeshComponent.hpp>
#include <SceneSystem/Components/SkeletonComponent.hpp>
#include <SceneSystem/Components/ScriptComponent.hpp>
#include <SceneSystem/Components/AudioEmitterComponent.hpp>
#include <SceneSystem/Components/AudioListenerComponent.hpp>
#include <SceneSystem/Components/PhysicsComponent.hpp>
#include <SceneSystem/Components/CameraComponent.hpp>
#include <SceneSystem/Components/PlayerComponent.hpp>
#include <SceneSystem/Components/TriggerComponent.hpp>
#include <SceneSystem/Components/DamageComponent.hpp>
#include <SceneSystem/Components/HealthComponent.hpp>
#include <SceneSystem/Behaviours/PlayerBehaviour.hpp>
#include <Graphics/Debug/DebugDraw.hpp>

#include "FontTexturePacking.hpp"
#include "ResourceBridge/ResourceTransfer.hpp"

using namespace Droplet;

// Callback for traces, connect this to your own trace function if you have one
static void TraceImpl(const char* inFMT, ...)
{
    // Format the message
    va_list list;
    va_start(list, inFMT);
    char buffer[1024];
    vsnprintf(buffer, sizeof(buffer), inFMT, list);
    va_end(list);

    // Print to the TTY
    std::cout << buffer << std::endl;
}

#ifdef JPH_ENABLE_ASSERTS

// Callback for asserts, connect this to your own assert handler if you have one
static bool AssertFailedImpl(const char* inExpression, const char* inMessage, const char* inFile, JPH::uint inLine)
{
    // Print to the TTY
    std::cout << inFile << ":" << inLine << ": (" << inExpression << ") " << (inMessage != nullptr ? inMessage : "") <<
        std::endl;

    // Breakpoint
    return true;
};

#endif // JPH_ENABLE_ASSERTS

// TEMP TEMP TEMP TEMP the bridge from production's scene output and resources to the sandbox renderer
namespace
{
    // -- Assets --

    /// @brief The entry for `id` in `assets`, or nullptr
    const Bridge::ResidentResource* Find(const std::vector<Bridge::ResidentResource>& assets, GUID id)
    {
        const auto assetIt = std::ranges::find(assets, id, &Bridge::ResidentResource::id);
        return assetIt != assets.end() ? &*assetIt : nullptr;
    }

    /// @brief True if `id` is resident and was uploaded from `revision` or newer
    bool IsResidentAt(const std::vector<Bridge::ResidentResource>& assets, GUID id, std::uint64_t revision)
    {
        const Bridge::ResidentResource* resident = Find(assets, id);
        return resident && resident->revision >= revision;
    }

    /// @brief Adds the mesh to `uploads` once the resource manager has loaded it
    void AddMesh(ResourceManager& resMan, Bridge::ResourceUploads& uploads, GUID id, std::uint64_t revision)
    {
        // not loaded yet: asked for again next frame (GetResource would hand over the fallback mesh)
        if (resMan.GetState(id) != ResourceState::Ready)
            return;
        const auto* mesh = resMan.GetResource<MeshResource>(id);
        if (!mesh || mesh->GetVertexData().empty() || mesh->GetIndexData().empty())
            return; // not loaded (yet): the placeholder cube

        uploads.meshes.push_back({
            .id = id,
            .revision = revision,
            .vertexData = mesh->GetVertexData(),
            .vertexStride = static_cast<std::uint32_t>(mesh->GetVertexByteSize()),
            .indices = mesh->GetIndexData()
        });
    }

    /// @brief The render-side filter for a texture's load setting
    ::Common::TextureFilter ToCommon(TextureResource::SamplerFilter p_filter)
    {
        return p_filter == TextureResource::SamplerFilter::Nearest ? ::Common::TextureFilter::Nearest : ::Common::TextureFilter::Linear;
    }

    /// @brief The render-side wrap mode for a texture's load setting
    ::Common::TextureWrap ToCommon(TextureResource::SamplerWrap p_wrap)
    {
        switch (p_wrap)
        {
        case TextureResource::SamplerWrap::Repeat: return ::Common::TextureWrap::Repeat;
        case TextureResource::SamplerWrap::MirroredRepeat: return ::Common::TextureWrap::MirroredRepeat;
        case TextureResource::SamplerWrap::ClampToBorder: return ::Common::TextureWrap::ClampToBorder;
        case TextureResource::SamplerWrap::ClampToEdge: break;
        }
        return ::Common::TextureWrap::ClampToEdge;
    }

    /// @brief Adds the texture's top mip level to `uploads` once the resource manager has loaded it
    void AddTexture(ResourceManager& resMan, Bridge::ResourceUploads& uploads, GUID id, std::uint64_t revision)
    {
        // not loaded yet: asked for again next frame (GetResource would hand over the fallback texture)
        if (resMan.GetState(id) != ResourceState::Ready)
            return;
        const auto* texture = resMan.GetResource<Texture2DResource>(id);
        if (!texture)
        {
            return; // not loaded (yet): the placeholder texture
        }

        // RGBA8 only: a compressed texture is smaller than this and shows the placeholder
        const std::size_t topLevelBytes = static_cast<std::size_t>(texture->GetWidth()) * texture->GetHeight() * 4;
        const std::span<const std::byte> pixels = texture->GetPixelData();
        if (pixels.size() < topLevelBytes)
        {
            return;
        }

        const TextureResource::SamplerSettings& sampler = texture->GetSamplerSettings();
        uploads.textures.push_back({
            .id = id,
            .revision = revision,
            .width = texture->GetWidth(),
            .height = texture->GetHeight(),
            .format = ::Common::PixelFormat::RGBA8_UNORM, // as production's targets
            .pixels = pixels.first(topLevelBytes),
            .sampling = ::Common::TextureSampling{
                .generateMips = texture->GetGenerateMipmaps(), // the renderer builds the chain from the top level
                .filter = ToCommon(sampler.filter),
                .mipFilter = ToCommon(sampler.mipFilter),
                .wrapU = ToCommon(sampler.wrapU),
                .wrapV = ToCommon(sampler.wrapV),
                .maxAnisotropy = sampler.maxAnisotropy,
                .mipLodBias = sampler.mipLodBias
            }
        });
    }
    
    void AddFont(ResourceManager& p_resMan, Bridge::ResourceUploads& p_uploads, GUID p_id, std::uint64_t p_revision)
    {
        ZoneScopedN("Text / Prepare font upload")
        
        if (p_resMan.GetState(p_id) != ResourceState::Ready)
            return;
        
        const FontResource* font = p_resMan.GetResource<FontResource>(p_id);
        if (!font)
            return;
        
        auto packed = Graphics::Text::PackFontTexture(*font);
        size_t byteCount = packed.texels.size() * sizeof(glm::vec4);
        
        auto& owned = p_uploads.ownedPixelData.emplace_back(byteCount);
        
        std::memcpy(owned.data(), packed.texels.data(), byteCount);
        
        p_uploads.textures.push_back(Bridge::TextureUpload{
            .id = p_id,
            .revision = p_revision,
            .width = packed.width,
            .height = packed.height,
            .format = Common::PixelFormat::RGBA32_FLOAT,
            .pixels = std::span<const std::byte>(owned),
            .sampling = Common::TextureSampling{
                .generateMips = false,
                .filter = Common::TextureFilter::Nearest,
                .mipFilter = Common::TextureFilter::Nearest,
                .maxAnisotropy = 1.0f
            }
        });
    }

    /// @brief Adds the default scene shader; production's own shaders need bindless
    void AddShader(ResourceManager& resMan, Bridge::ResourceUploads& uploads, GUID id, std::uint64_t revision)
    {
        // not loaded yet: asked for again next frame (GetResource would hand over the fallback shader)
        if (resMan.GetState(id) != ResourceState::Ready)
        {
            return;
        }
        const auto* shader = resMan.GetResource<ShaderResource>(id);
        if (!shader)
        {
            return;
        }

        // compute, mesh and task stages have no graphics pipeline slot: skipped
        const ShaderResource::ShaderType type = shader->GetType();
        Bridge::ShaderStage stage{};
        switch (type)
        {
        case ShaderResource::ShaderType::Vertex: stage = Bridge::ShaderStage::Vertex; break;
        case ShaderResource::ShaderType::TessellationControl: stage = Bridge::ShaderStage::TessControl; break;
        case ShaderResource::ShaderType::TessellationEvaluation: stage = Bridge::ShaderStage::TessEvaluation; break;
        case ShaderResource::ShaderType::Geometry: stage = Bridge::ShaderStage::Geometry; break;
        case ShaderResource::ShaderType::Fragment: stage = Bridge::ShaderStage::Fragment; break;
        default: return;
        }

        // no byte code (released from RAM): uploaded empty, the renderer reports it and draws with the defaults
        const Slang::ComPtr<slang::IBlob> byteCode = shader->GetByteCode();
        const std::span<const std::byte> spirv = byteCode
            ? std::span(static_cast<const std::byte*>(byteCode->getBufferPointer()), byteCode->getBufferSize())
            : std::span<const std::byte>{};

        uploads.shaders.push_back({
            .id = id,
            .revision = revision, // the resource manager's reload count: a newer one replaces the GPU shader
            .stage = stage,
            .spirv = spirv,
            .entryPoint = "main"
        });
    }

    /// @brief The uploads for what `required` needs and the GPU lacks
    /**
     * @brief Starts loading a required shader that nothing holds a handle to (e.g. an editor shader override)
     * @param p_loaded The handles kept by the engine, so the shaders stay loaded
     * @param p_id The shader's GUID
     */
    void RequestShader(std::unordered_map<GUID, StaticResourceHandle<ShaderResource>>& p_loaded, GUID p_id)
    {
        if (p_id == C_INVALID_GUID || p_loaded.contains(p_id))
        {
            return;
        }
        ResourceManager& resMan = ResourceManager::GetInstance();
        if (resMan.GetState(p_id) == ResourceState::Unloaded)
        {
            p_loaded.emplace(p_id, resMan.LoadResource<ShaderResource>(p_id));
        }
    }

    Bridge::ResourceUploads ProvideAssets(const Bridge::RequiredResources& required,
                                          const Bridge::ResidentResources& resident,
                                          std::unordered_map<GUID, StaticResourceHandle<ShaderResource>>& requestedShaders)
    {
        ResourceManager& resMan = ResourceManager::GetInstance();
        Bridge::ResourceUploads uploads;

        // an asset is uploaded again once it was reloaded since (its revision moved on)
        for (const GUID id : required.meshes)
        {
            const std::uint64_t revision = resMan.GetRevision(id);
            if (!IsResidentAt(resident.meshes, id, revision))
                AddMesh(resMan, uploads, id, revision);
        }
        for (const GUID id : required.textures)
        {
            const std::uint64_t revision = resMan.GetRevision(id);
            if (!IsResidentAt(resident.textures, id, revision))
                AddTexture(resMan, uploads, id, revision);
        }
        for (const GUID id : required.shaders)
        {
            // uploaded again when the resource was reloaded since; a failed one is retried only for a newer revision
            const std::uint64_t revision = resMan.GetRevision(id);
            const Bridge::ResidentResource* residentShader = Find(resident.shaders, id);
            const Bridge::ResidentResource* failed = Find(resident.failedShaders, id);
            const bool upToDate = residentShader && residentShader->revision >= revision;
            const bool failedAtRevision = failed && failed->revision >= revision;
            if (!upToDate && !failedAtRevision)
            {
                RequestShader(requestedShaders, id);
                AddShader(resMan, uploads, id, revision);
            }
        }
        for (const GUID id : required.fonts)
        {
            const std::uint64_t revision = resMan.GetRevision(id);
            if (!IsResidentAt(resident.textures, id, revision))
                AddFont(resMan, uploads, id, revision);
        }
        return uploads;
    }

    // -- World --

    /**
     * @brief Loads a shader by its display name, once it is registered
     * @param p_handle The handle to load into; left as it is once valid
     * @param p_name The shader's display name
     */
    void LoadDefaultShader(StaticResourceHandle<ShaderResource>& p_handle, const char* p_name)
    {
        if (p_handle.IsValid())
        {
            return;
        }
        ResourceManager& resMan = ResourceManager::GetInstance();
        MetaEntry entry;
        if (resMan.GetResourceMetaEntry(std::string(p_name), entry))
        {
            p_handle = resMan.LoadResource<ShaderResource>(entry.guid);
        }
    }
}

Engine::Engine(EngineConfig p_config)
    : m_updateFlagsSetter(p_config.UpdateFlags),
      m_window(p_config.WindowConfig),
      m_surfaceProvider(m_window.GetSDLWindow()),
#ifdef _EDITOR
      m_imguiFrame(m_window.GetSDLWindow()),
#endif
      m_renderer(m_surfaceProvider)
{
    ZoneScoped;

#ifdef _EDITOR
    m_renderer.InitImGui(); // the backend needs the context ImGuiFrame created
#endif

    ResourceManager::GetInstance().Initialize(ROOT_PATH "/Assets");
    ThreadPool::GetInstance().Initialize();

    JPH::RegisterDefaultAllocator();
    JPH::Trace = TraceImpl;
#ifdef JPH_DEBUG
    JPH::JPH_IF_ENABLE_ASSERTS(AssertFailed = AssertFailedImpl;)
#endif
    JPH::Factory::sInstance = new JPH::Factory();
    JPH::RegisterTypes();


    // --- Setup Resource Manager ---
    std::filesystem::path assetDir = std::filesystem::path(ROOT_PATH "/Assets");

    // HACK: DON'T DO THIS
    ResourceManager& resManInstance = ResourceManager::GetInstance();
    resManInstance.Initialize(assetDir);

    // Register scanners
    // TODO: Don't hardcode accepted extensions in Engine constructor (Why wouldn't we? This is where we define what assets the engine supports)
    resManInstance.RegisterAssetScanner({".fbx", ".glb", ".gltf", ".obj"}, IO::AssimpFormat::ScanAssetResources);
    resManInstance.RegisterAssetScanner({".png", ".jpg", ".jpeg", ".ktx", ".dds"}, IO::GliFormat::ScanAssetResources);
    resManInstance.RegisterAssetScanner({".slang"}, IO::SlangFormat::ScanAssetResources);
    resManInstance.RegisterAssetScanner({".ogg"}, IO::AudioFormat::ScanAssetResources);
	resManInstance.RegisterAssetScanner({".slug"}, IO::FontFormat::ScanAssetResources);
    resManInstance.RegisterAssetScanner({".material"}, IO::MaterialFormat::ScanAssetResources);
	
    // Register resources
    resManInstance.RegisterResourceType<Texture2DResource>();
    resManInstance.RegisterResourceType<MeshResource>();
    resManInstance.RegisterResourceType<SkinnedMeshResource>();
    resManInstance.RegisterResourceType<AnimationResource>();
    resManInstance.RegisterResourceType<ShaderResource>();
    resManInstance.RegisterResourceType<MaterialResource>();
    resManInstance.RegisterResourceType<FontResource>();
    // Don't register SoundResource for now /Arvid

    // Register base items and set the item registry for the scene manager
    Game::RegisterBaseItems(m_itemRegistry);
    m_sceneManager.SetItemRegistry(&m_itemRegistry);

    // Register engine behaviours
    Droplet::RegisterEngineBehaviours();

    // Register game behaviours
    Droplet::Game::RegisterGameBehaviours();

    // Register engine components
    Droplet::RegisterEngineComponents();

    //register game components
    Droplet::Game::RegisterGameComponents();

    // Script Init
    Script::ScriptSystem::Get().Initialize(m_sceneManager);

    // Audio Init
    Audio::AudioSystem::GetInstance().Initialize();

    GameInput::Get().SetMainWindow(m_window.GetSDLWindow());
	
	m_sceneManager.DeserializeBehaviours(); // Placing this here for now
}

Engine::~Engine()
{
    ZoneScoped;

    // Make sure we detach our behaviours from Scene Manager before Scene Manager might destroy them
    for (const auto& behaviour : m_sceneManager.GetBehaviours())
    {
        if (auto* scriptBehaviour = dynamic_cast<Scene::ScriptBehaviour*>(behaviour.get()))
        {
            scriptBehaviour->AttachScript("");
        }
    }

    Shutdown();
}

void Engine::Shutdown()
{
    Audio::AudioSystem::GetInstance().Shutdown();
    ThreadPool::GetInstance().Shutdown();
    Script::ScriptSystem::Get().Shutdown();
}

DROPLET_RETURNTYPE Engine::Update()
{
    ZoneScopedC(tracy::Color::PaleTurquoise1);

    // Time
    Time::Get().Update();

    // Inputs
    GameInput::Get().Update();

    // Window
    SDL_Event event{};
    while (SDL_PollEvent(&event))
    {
#ifdef TRACY_ENABLE
        ZoneNamedNC(eventZone, "Event", tracy::Color::MistyRose1, true);

        constexpr int eventStrMaxLen = 256;
        char eventStrBuf[eventStrMaxLen]{};
        int eventStrLen = SDL_GetEventDescription(&event, eventStrBuf, eventStrMaxLen);

        ZoneTextV(eventZone, eventStrBuf, eventStrLen);
#endif
#ifdef _EDITOR
        m_imguiFrame.ProcessEvent(event); // before the listeners, which may ask ImGui whether it wants input
#endif
        // Call all event listeners
        for (int i = 0; i < m_eventListeners.size(); i++)
        {
            m_eventListeners[i](event);
        }

        switch (event.type)
        {
        case SDL_EVENT_QUIT:
            FrameMark;
            return DROPLET_RETURNTYPE::EXIT;

        case SDL_EVENT_WINDOW_RESIZED:
            m_renderer.OnResize();
            break;

        case SDL_EVENT_WINDOW_MINIMIZED:
            m_renderer.OnMinimize();
            break;

        case SDL_EVENT_WINDOW_RESTORED:
        case SDL_EVENT_WINDOW_MAXIMIZED: // un-minimising a maximised window reports MAXIMIZED
            m_renderer.OnRestore();
            break;

        default:
            break;
        }

        GameInput::Get().ProcessEvent(event);
    }
    

    // Scenesystem
    m_sceneManager.Update();

    #ifndef _EDITOR
        FitMainCameraToSwapchain(); // scene manager populates its render cameras in the update loop
                                    // ideally we would resize before it, but GetMainCamera is empty
                                    // so this way we sync but lag one frame on octree culling.
    #endif
    // ResourceManager

    ResourceManager::GetInstance().Update();

    Audio::AudioSystem::GetInstance().Update();

    return DROPLET_RETURNTYPE::OK;
}


#ifndef _EDITOR
void Engine::FitMainCameraToSwapchain()
{
    const vk::Extent2D extent = m_renderer.SwapchainExtent();
    const glm::ivec2 size{ static_cast<int>(extent.width), static_cast<int>(extent.height) };
    const std::shared_ptr<Scene::CameraComponent> camera = m_sceneManager.GetMainCamera().lock();
    if (!camera || size.x <= 0 || size.y <= 0)
    {
        return;
    }
    
    camera->SetResolution(size);
    // resize overlays to match
    for (const std::weak_ptr<Scene::Node>& overlay : camera->GetOverlayCameras())
    {
        const std::shared_ptr<Scene::Node> node = overlay.lock();
        if (const auto overlayCamera = node ? node->GetComponent<Scene::CameraComponent>() : nullptr)
        {
            overlayCamera->SetResolution(size);
        }
    }
}
#endif


void Engine::BeginFrame()
{
#ifdef _EDITOR
    m_imguiFrame.Begin(m_renderer);
#endif
}

DROPLET_RETURNTYPE Engine::Render(std::span<const Common::CameraRenderData> p_extraCameras)
{
    using namespace Droplet::Graphics;
    ZoneScopedC(tracy::Color::SkyBlue1)

    // the scene's cameras and the editor's. // TODO: check post-process
    // what an object without loaded shaders is drawn with
    LoadDefaultShader(m_defaultVertexShader, "Base.VS");
    LoadDefaultShader(m_defaultFragmentShader, "Base.FS");

    Render::RenderWorld world {
        .cameras = m_sceneManager.GetRenderData(),
        .defaultVertexShader = m_defaultVertexShader.GetGUID(),
        .defaultFragmentShader = m_defaultFragmentShader.GetGUID(),
        .time = Time::Get().GetRuntime(), // seconds since start, for shaders
        .lights = m_sceneManager.GetLightData()
    };
    world.cameras.insert(world.cameras.end(), p_extraCameras.begin(), p_extraCameras.end());

    // DebugDraw's meshes, in the cameras that show debug drawing
    const std::vector<std::shared_ptr<const Common::DynamicMeshData>> debugMeshes = Graphics::Debug::DebugDraw::GetFrameMeshes();
    for (Common::CameraRenderData& camera : world.cameras)
    {
        if (!camera.debug)
        {
            // only draw debug geometry on cameras that are flagged for debug drawing
            continue;
        }
        for (const std::shared_ptr<const Common::DynamicMeshData>& mesh : debugMeshes)
        {
            camera.renderData.push_back({.transform = glm::mat4{1.0f}, .dynamicMesh = mesh});
        }
    }

    // ImGui gets drawn as an overlay. Skip if we're not in editor mode
    ImDrawData* overlay = nullptr;
#ifdef _EDITOR
    overlay = m_imguiFrame.End();
    const Bridge::RequiredResources required = Bridge::RequiredResourcesOf(
        world, Vulkan::Renderer::ImGuiImages(*overlay));
    m_renderer.SetCompositeScene(false); // the editor's windows show the cameras
#else
    // In game mode we don't render to imgui, so we pick the camera in the world with the highest priority (lowest value).
    // overlay cameras draw onto another camera's image, so they are never presented
    std::unordered_set<GUID> overlays; // track unique ids
    for (const Common::CameraRenderData& camera : world.cameras)
    {
        overlays.insert(camera.overlayTargets.begin(), camera.overlayTargets.end());
    }
    
    auto sceneCameras = world.cameras | std::views::filter([&overlays](const Common::CameraRenderData& camera)
    {
        return !overlays.contains(camera.target.id);
    });

    const auto presented = std::ranges::min_element(sceneCameras, {}, &Common::CameraRenderData::priority);
    
    if(presented != sceneCameras.end())
    {
        world.presentedId = presented->target.id;
    }
    const Bridge::RequiredResources required = Bridge::RequiredResourcesOf(world);
#endif
    m_renderer.Upload(ProvideAssets(required, m_renderer.Residents(), m_requestedShaders));

    m_renderer.Render(world, overlay);

    m_sceneManager.PostRender(); // clears the cameras' render data

    return DROPLET_RETURNTYPE::OK;
}
