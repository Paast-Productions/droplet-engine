#include "resource/ResourceManager.hpp"

#include "Core/StringUtils.hpp"
#include "resource/meta/MetaUtils.hpp"
#include <tracy/public/tracy/Tracy.hpp>

#include <algorithm>
#include <print>

namespace Droplet
{
    namespace
    {
#ifdef _EDITOR
        /// @brief How often the asset and meta files of live resources are checked for changes.
        constexpr std::chrono::milliseconds C_FILE_CHECK_INTERVAL{ 500 };

        /// @return The last write time of the file, or an empty optional if it cannot be read.
        std::optional<std::filesystem::file_time_type> LastWriteTime(const std::filesystem::path &p_path)
        {
            std::error_code errorCode;
            const std::filesystem::file_time_type writeTime = std::filesystem::last_write_time(p_path, errorCode);
            if (errorCode)
            {
                return std::nullopt;
            }
            return writeTime;
        }
#endif

        /// @brief True while a load or upload of the resource is pending. Such a resource must not be reloaded or have its
        ///        meta entry replaced.
        bool IsInFlight(ResourceState p_state)
        {
            return p_state == ResourceState::LoadingAsync || p_state == ResourceState::Queued || p_state == ResourceState::Uploading;
        }
    }

    void ResourceManager::Initialize(const std::filesystem::path &p_rootDirectory)
    {
        ZoneScoped;

        if (m_isInitialized)
        {
            // TODO: (LOGGING) Log warning: RM already initialized
            return;
        }
        

        try
        {
            m_registry.ScanDirectory(p_rootDirectory);
        }
        catch (...)
        {
            // TODO: (LOGGING) Log error: Directory does not exist
            m_isInitialized = false;
            return;
        }
        
        m_isInitialized = true;
        m_rootDirectory = p_rootDirectory;

        m_loadDispatchers[StaticResourceType::Sound] = [this](GUID p_guid, MetaEntry p_metaEntry)
        {
            DispatchSoundLoad(p_guid, p_metaEntry);
        };
    }

    void ResourceManager::Update()
    {
		ZoneScopedC(tracy::Color::PaleGreen1);

        assert(m_isInitialized && "Resource manager is not initialized.");
        
        // User callbacks are collected under the lock and invoked after it is released.
        std::vector<std::function<void()>> deferredCallbacks;
        std::vector<GUID> changedResources;
        std::unique_lock<std::recursive_mutex> lock(m_mutex);

        // A possible performance improvement for this function could be to limit the number of processed load and register
        // operations per call.
        
        // --- Process Register Results ---
        AsyncRegisterResult regRes;
        while (m_asyncRegisterResults.Pop(regRes))
        {
            // Compare found resources with ones already registered for this asset (if there are any) and determine
            // which are old (keep), which are new (add) and which have been erased (remove).
            std::vector<MetaEntry> newMetaData = CompareAndCompileMetaData(regRes.relAssetPath, regRes.foundResources);
                
            // Update internal catalog
            for (const auto &entry : newMetaData)
            {
                m_registry.RegisterMetaEntry(regRes.relAssetPath.generic_string(), entry);
            }
            
            if (regRes.onCompleteCallback)
            {
                deferredCallbacks.emplace_back([callback = regRes.onCompleteCallback, succeeded = regRes.succeeded, newMetaData]()
                {
                    callback(succeeded, newMetaData);
                });
            }
                
            // Push metafile write operation to worker thread
            ThreadPool::GetInstance().PushTask([metaPath = std::move(regRes.absoluteMetaPath), metaData = std::move(newMetaData)]()
            {
               MetaUtils::Write(metaPath, metaData); 
            });
        }
        
        // --- Process Load Results ---
        std::vector<GUID> finishedReloads;
        AsyncLoadResult loadRes;
        while (m_asyncLoadResults.Pop(loadRes))
        {
            void* resourcePtr = loadRes.resource;
            auto soundIt = m_pendingSoundLoads.find(loadRes.guid);
            if (soundIt != m_pendingSoundLoads.end())
            {
                resourcePtr = soundIt->second;
                m_pendingSoundLoads.erase(soundIt);
            }
            
            auto it = m_liveResources.find(loadRes.guid);
            if (it == m_liveResources.end())
            {
                // Resource was destroyed before load finished
                delete static_cast<IResource*>(resourcePtr); // Release the allocated resource
                continue;
            }
            
            LiveResource &liveResource = it->second;
            
            if (!loadRes.succeeded)
            {
                liveResource.state = ResourceState::Failed;
                delete static_cast<IResource*>(resourcePtr);
                
                // Trigger callbacks
                std::vector<std::function<void()>> callbacksToInvoke;
                callbacksToInvoke.swap(liveResource.loadCallbacks);
                for (auto &callback : callbacksToInvoke)
                {
                    deferredCallbacks.push_back(std::move(callback));
                }

                if (liveResource.reloadPending)
                {
                    liveResource.reloadPending = false;
                    finishedReloads.push_back(loadRes.guid);
                }
                
                continue;
            }

            liveResource.resource.reset(static_cast<IStaticResource*>(resourcePtr));
            liveResource.state = ResourceState::Ready;
            
            std::vector<std::function<void()>> callbacksToInvoke;
            callbacksToInvoke.swap(liveResource.loadCallbacks);
            
            // Invoke all callbacks registered for the resource
            for (auto &callback : callbacksToInvoke)
            {
                deferredCallbacks.push_back(std::move(callback));
            }

            if (liveResource.reloadPending)
            {
                liveResource.reloadPending = false;
                finishedReloads.push_back(loadRes.guid);
            }
        }

        for (const GUID guid : finishedReloads)
        {
            for (const auto &callback : m_reloadCallbacks)
            {
                deferredCallbacks.push_back([callback, guid]()
                {
                    callback(guid);
                });
            }
        }

#ifdef _EDITOR
        // Asset and meta files of live resources are watched in the editor, so edits made while it runs are picked up
        const auto now = std::chrono::steady_clock::now();
        if (now - m_lastFileCheck >= C_FILE_CHECK_INTERVAL)
        {
            m_lastFileCheck = now;
            CollectChangedResources(changedResources);
        }
#endif

        lock.unlock();

        for (auto &callback : deferredCallbacks)
        {
            callback();
        }

        for (const GUID guid : changedResources)
        {
            std::println("[ResourceManager] Reloading resource {}: its asset, meta file or load settings changed.", guid);
            ReloadResource(guid);
        }
    }

    std::filesystem::path ResourceManager::GetRootDirectory() const
    {
        return m_rootDirectory;
    }

    void ResourceManager::RegisterAsset(const std::filesystem::path &p_relAssetPath, 
        std::function<void(bool p_succeeded, const std::vector<MetaEntry>&)> p_onComplete)
    {
        ZoneScoped;
        assert(m_isInitialized && "Resource manager is not initialized.");
        
        std::filesystem::path relAssetPath(p_relAssetPath);
        if (relAssetPath.is_absolute())
        {
            // TODO: (LOGGING) Log error here
            return;
        }
        
        // Calculate absolute path for loaders
        std::filesystem::path absAssetPath = m_rootDirectory / relAssetPath;
        std::filesystem::path absMetaPath = absAssetPath.generic_string() + ".meta";
        
        std::string ext = absAssetPath.extension().generic_string();
        StringUtils::ToLowerInPlace(ext);
        
        auto it = m_assetScanners.find(ext);
        if (it == m_assetScanners.end())
        {
            // No Scanner was found
            if (p_onComplete) p_onComplete(false, {});
            return;
        }
        AssetScannerFunc scannerFunc = it->second;
        
        ThreadPool::GetInstance().PushTask([this, absAssetPath, relAssetPath, absMetaPath, scannerFunc, p_onComplete](){
            // --- Async Worker Thread ---
            AsyncRegisterResult res;
            res.relAssetPath = relAssetPath; // Relative for registry
            res.absoluteMetaPath = absMetaPath; // Absolute for meta write
            res.onCompleteCallback = p_onComplete;

            try
            {
                res.foundResources = scannerFunc(absAssetPath); // Scan the asset for resources
                res.succeeded = true;
            }
            catch (...)
            {
                res.succeeded = false;
            }
            
            m_asyncRegisterResults.Push(res);
        });
    }
    
    std::vector<const MetaEntry *> ResourceManager::GetRegisteredResources(StaticResourceType p_type) const
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        return m_registry.GetEntries(p_type);
    }

    bool ResourceManager::GetResourceMetaEntry(const GUID p_guid, MetaEntry &p_metaEntry) const
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        return m_registry.GetResourceMetaData(p_guid, p_metaEntry);
    }
    
    bool ResourceManager::GetResourceMetaEntry(const std::string &p_resourceName, MetaEntry &p_metaEntry) const
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        return m_registry.GetResourceMetaData(p_resourceName, p_metaEntry);
    }

    std::vector<MetaLoadSettings::Descriptor> ResourceManager::GetSettingsSchema(StaticResourceType p_type) const
    {
        return MetaUtils::GetSettingsSchema(p_type);
    }

    bool ResourceManager::UpdateMetaEntry(GUID p_guid, const MetaEntry &p_updatedEntry, bool hotReload)
    {
        ZoneScoped;

        assert(m_isInitialized && "Resource manager is not initialized.");
        
        std::unique_lock<std::recursive_mutex> lock(m_mutex);

        // Safety check to not change meta while a worker thread could be reading from it
        ResourceState state = GetState(p_guid);
        if (state == ResourceState::LoadingAsync || state == ResourceState::Queued || state == ResourceState::Uploading)
        {
            // TODO: (LOGGING) Log warning
            return false;
        }
        
        // Sanitize entry
        MetaEntry originalEntry;
        if (!m_registry.GetResourceMetaData(p_guid, originalEntry))
        {
            return false;
        }
        
        MetaEntry sanitizedEntry = p_updatedEntry;
        sanitizedEntry.guid = originalEntry.guid;
        sanitizedEntry.type = originalEntry.type;
        sanitizedEntry.relAssetPath = originalEntry.relAssetPath;
        
        // Fetch meta list from asset
        std::string relAssetPathStr = sanitizedEntry.relAssetPath;
        std::vector<MetaEntry> assetMetaData;
        if (!m_registry.GetCachedMetaDataForAsset(relAssetPathStr, assetMetaData))
        {
            // TODO: (LOGGING) Log asset not being registered
            return false;
        }
        
        // Replace old entry in our vector
        for (auto &entry : assetMetaData)
        {
            if (entry.guid == p_guid)
            {
                entry = sanitizedEntry;
                break;
            }
        }
        m_registry.RegisterMetaEntry(relAssetPathStr, sanitizedEntry);

        // Without a hot-reload the live resource keeps its data, so the new settings count as loaded and the file watch
        // does not reload it for them
        if (!hotReload)
        {
            if (auto liveIt = m_liveResources.find(p_guid); liveIt != m_liveResources.end())
            {
                liveIt->second.loadedSettings = sanitizedEntry.loadSettings;
            }
        }
        
        // Push an overwrite task to a worker thread
        std::filesystem::path absMetaPath = m_rootDirectory / (relAssetPathStr + ".meta");
        ThreadPool::GetInstance().PushTask([metaPath = absMetaPath, metaData = std::move(assetMetaData)]()
        {
           MetaUtils::Write(metaPath, metaData); 
        });
        
        lock.unlock();
        if (hotReload)
        {
            ReloadResource(p_guid);
        }
        
        return true;
    }

    void ResourceManager::IncrementRef(GUID p_guid)
    {
        assert(m_isInitialized && "Resource manager is not initialized.");
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        
        auto it = m_liveResources.find(p_guid);
        if (it != m_liveResources.end())
        {
            it->second.refCount += 1;
        }
    }

    void ResourceManager::DecrementRef(GUID p_guid)
    {
        assert(m_isInitialized && "Resource manager is not initialized.");
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        
        auto it = m_liveResources.find(p_guid);
        if (it != m_liveResources.end())
        {
            if (--it->second.refCount == 0)
            {
                if (it->second.type == StaticResourceType::Sound)
                {
                    Audio::AudioSystem::GetInstance().UnloadSound(reinterpret_cast<SoundResource*>(it->second.resource.get()));
                }
                
                m_liveResources.erase(it);
            }
        }
    }

    std::uint32_t ResourceManager::GetRef(GUID p_guid)
    {
        assert(m_isInitialized && "Resource manager is not initialized.");
        std::lock_guard<std::recursive_mutex> lock(m_mutex);

        auto it = m_liveResources.find(p_guid);
        if (it != m_liveResources.end())
        {
            return it->second.refCount;
        }
        else
        {
            return C_INVALID_GUID;
        }
    }

    ResourceState ResourceManager::GetState(GUID p_guid)
    {
        assert(m_isInitialized && "Resource manager is not initialized.");
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
            
        auto it = m_liveResources.find(p_guid);
        if (it != m_liveResources.end())
        {
            return it->second.state;
        }
            
        return ResourceState::Unloaded;
    }

    void ResourceManager::RegisterAssetScanner(const std::vector<std::string> &p_extensions,
        AssetScannerFunc p_scanFunc)
    {
        for (const std::string &ext : p_extensions)
        {
            std::string lowerExt = StringUtils::ToLower(ext);
            m_assetScanners[lowerExt] = p_scanFunc;
        }
    }

    bool ResourceManager::IsAssetSupported(const std::filesystem::path &p_path)
    {
        if (!p_path.has_extension())
        {
            return false;
        }
        
        std::string ext = p_path.extension().generic_string();
        StringUtils::ToLowerInPlace(ext);
        
        return m_assetScanners.contains(ext);
    }

    void ResourceManager::ReloadResource(GUID p_guid)
    {
        ZoneScoped;

        assert(m_isInitialized && "Resource manager is not initialized.");
        
        std::unique_lock<std::recursive_mutex> lock(m_mutex);
        
        auto it = m_liveResources.find(p_guid);
        if (it == m_liveResources.end())
        {
            return; // Not loaded
        }
        
        LiveResource &live = it->second;
        
        // Avoid ongoing loads/uploads
        if (IsInFlight(live.state))
        {
            return;
        }

        // The AudioSystem owns sounds and has to let go of the old one before its replacement is loaded
        if (live.type == StaticResourceType::Sound && live.resource)
        {
            Audio::AudioSystem::GetInstance().UnloadSound(static_cast<SoundResource*>(live.resource.get()));
        }
        live.resource.reset(); // Clear RAM
        live.state = ResourceState::LoadingAsync;
        live.reloadPending = true;
        ++m_revisions[p_guid];

        MetaEntry metaEntry; 
        if (m_registry.GetResourceMetaData(p_guid, metaEntry))
        {
            live.loadedSettings = metaEntry.loadSettings;
#ifdef _EDITOR
            WatchAsset(metaEntry.relAssetPath);
#endif

            // Look up the load dispatcher for the resource type and call it. Reload callbacks run once the load finishes.
            auto dispatcherIt = m_loadDispatchers.find(metaEntry.type);
            if (dispatcherIt != m_loadDispatchers.end())
            {
                dispatcherIt->second(p_guid, metaEntry);
                return;
            }

            // TODO: Log error (type is not registered)
            std::cerr << "[ResourceManager] Error: Resource type " << static_cast<int>(metaEntry.type) << " is not registered for loading.\n";
        }
        // TODO: Log error (resource with p_guid was not found)

        // Nothing was dispatched, so the reload is over: it has failed
        live.state = ResourceState::Failed;
        live.reloadPending = false;
        const std::vector<std::function<void(GUID)>> reloadCallbacks = m_reloadCallbacks;
        lock.unlock();

        for (const auto &callback : reloadCallbacks)
        {
            callback(p_guid);
        }
    }

    void ResourceManager::DispatchSoundLoad(GUID p_guid, const MetaEntry &p_metaEntry)
    {
        SoundType type = p_metaEntry.loadSettings.value(MetaLoadSettings::C_SOUND_TYPE.key, MetaLoadSettings::C_SOUND_TYPE.defaultValue);
        auto capturedFlags = p_metaEntry.loadFlags;

        // Sound resources are handled by AudioSystem
        std::filesystem::path absAssetPath = std::filesystem::absolute(m_rootDirectory) / p_metaEntry.relAssetPath;
        std::unique_ptr<SoundResource> loadedResource = Audio::AudioSystem::GetInstance().LoadSound(absAssetPath, type, [this, p_guid, capturedFlags](bool success)
        {
            AsyncLoadResult res;
            res.succeeded = success;
            res.guid = p_guid;
            res.resource = nullptr;
            res.loadFlags = capturedFlags;

            m_asyncLoadResults.Push(res);
        });

        if (loadedResource) m_pendingSoundLoads[p_guid] = loadedResource.release();
    }

#ifdef _EDITOR
    void ResourceManager::WatchAsset(const std::string &p_relAssetPath)
    {
        m_watchedAssets.try_emplace(p_relAssetPath, WatchedFiles{
            LastWriteTime(m_rootDirectory / p_relAssetPath),
            LastWriteTime(m_rootDirectory / (p_relAssetPath + ".meta"))
        });
    }

    void ResourceManager::CollectChangedResources(std::vector<GUID> &p_changed)
    {
        ZoneScoped;

        // The live resources of each asset. An asset with a load in flight is left alone until the load is over.
        struct LiveAsset
        {
            std::vector<GUID> guids;
            bool busy = false;
        };
        std::unordered_map<std::string, LiveAsset> liveAssets;
        for (const auto &[guid, live] : m_liveResources)
        {
            MetaEntry metaEntry;
            if (!m_registry.GetResourceMetaData(guid, metaEntry))
            {
                continue;
            }

            LiveAsset &asset = liveAssets[metaEntry.relAssetPath];
            asset.guids.push_back(guid);
            asset.busy = asset.busy || IsInFlight(live.state);
        }

        // Assets that have no live resources are forgotten, and watched again when they are loaded again
        std::erase_if(m_watchedAssets, [&liveAssets](const auto &watched)
        {
            return !liveAssets.contains(watched.first);
        });

        for (const auto &[relAssetPath, asset] : liveAssets)
        {
            if (asset.busy)
            {
                continue;
            }

            const std::filesystem::path absAssetPath = m_rootDirectory / relAssetPath;
            const std::filesystem::path absMetaPath = m_rootDirectory / (relAssetPath + ".meta");
            const WatchedFiles current{ LastWriteTime(absAssetPath), LastWriteTime(absMetaPath) };

            auto [watchedIt, firstSeen] = m_watchedAssets.try_emplace(relAssetPath, current);
            if (firstSeen)
            {
                continue;
            }
            WatchedFiles &watched = watchedIt->second;

            if (current.metaTime != watched.metaTime && current.metaTime)
            {
                // Settings may have been edited by hand. A meta file that is mid-write does not parse yet and is read again.
                std::vector<MetaEntry> fileEntries;
                if (MetaUtils::Read(absMetaPath, fileEntries))
                {
                    watched.metaTime = current.metaTime;
                    for (MetaEntry &fileEntry : fileEntries)
                    {
                        MetaEntry registered;
                        if (!m_registry.GetResourceMetaData(fileEntry.guid, registered) || registered.relAssetPath != relAssetPath)
                        {
                            continue;
                        }

                        // Type and location are owned by the registry; everything else comes from the file
                        fileEntry.type = registered.type;
                        fileEntry.relAssetPath = relAssetPath;
                        m_registry.RegisterMetaEntry(relAssetPath, fileEntry);
                    }
                }
            }
            else if (current.metaTime != watched.metaTime)
            {
                watched.metaTime = current.metaTime;
            }

            if (current.assetTime != watched.assetTime)
            {
                watched.assetTime = current.assetTime;
                for (const GUID guid : asset.guids)
                {
                    p_changed.push_back(guid);
                }
            }
        }

        // Any resource whose settings differ from the ones it was loaded with is reloaded
        for (const auto &[guid, live] : m_liveResources)
        {
            MetaEntry metaEntry;
            if (IsInFlight(live.state) || !m_registry.GetResourceMetaData(guid, metaEntry))
            {
                continue;
            }

            if (metaEntry.loadSettings != live.loadedSettings)
            {
                p_changed.push_back(guid);
            }
        }

        std::sort(p_changed.begin(), p_changed.end());
        p_changed.erase(std::unique(p_changed.begin(), p_changed.end()), p_changed.end());
    }

#endif

    void ResourceManager::RegisterReloadCallback(std::function<void(GUID)> p_onReload)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        if (p_onReload)
        {
            m_reloadCallbacks.push_back(std::move(p_onReload));
        }
    }

    std::uint64_t ResourceManager::GetRevision(GUID p_guid) const
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        const auto revisionIt = m_revisions.find(p_guid);
        return revisionIt != m_revisions.end() ? revisionIt->second : 0;
    }

    void ResourceManager::RemoveResourceMeta(const GUID p_guid, bool p_forceRemove)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);

        if (!p_forceRemove)
        {
            if (GetRef(p_guid) > 0)
            {
                throw std::runtime_error("Cannot remove resource because it is in use");
            }
        }
        
        MetaEntry metaEntry;
        m_registry.GetResourceMetaData(p_guid, metaEntry);
        
        const std::filesystem::path path = m_rootDirectory / (metaEntry.relAssetPath + ".meta");
        if (!std::filesystem::remove(path))
        {
            Debug::Log(Debug::LogType::Warning, "Could not remove resource " + path.generic_string());
            return;
        }
        m_registry.RemoveMetaEntry(p_guid);
        m_liveResources.erase(p_guid);
    }

    std::vector<MetaEntry> ResourceManager::CompareAndCompileMetaData(const std::filesystem::path &p_relAssetPath,
                                                                      const std::vector<std::pair<StaticResourceType, std::string>> &p_foundResources)
    {
        ZoneScoped;

        std::vector<MetaEntry> oldMetaData;
        m_registry.GetCachedMetaDataForAsset(p_relAssetPath.generic_string(), oldMetaData); // If it fails, old metadata remains empty
        
        std::vector<MetaEntry> out;
        out.reserve(p_foundResources.size());
        
        // Iterate over the resources that were found in the asset
        for (const auto& [foundType, foundName] : p_foundResources)
        {
            // Try to find an existing match in the old metadata
            auto it = std::find_if(oldMetaData.begin(), oldMetaData.end(),
                [&](const MetaEntry &existingEntry)
                {
                    return existingEntry.type == foundType && existingEntry.sourceName == foundName;
                }
            );
            
            if (it != oldMetaData.end())
            {
                // Resource already exists in the old metadata -> copy it to the new metadata
                out.push_back(*it);
            }
            else
            {
                // Resource does not exist in the old metadata -> create a new entry for it
                out.push_back(MetaUtils::GenerateDefaultMetaEntry(foundType, foundName, p_relAssetPath.generic_string()));
            }
        }
        
        return out;
    }
}
