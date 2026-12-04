#pragma once

#include <string>
#include <memory>
#include <mutex>
#include <filesystem>
#include <cassert>
#include <functional>
#include <optional>
#include <typeindex>
#include <chrono>

#include "Resource/Meta/MetaUtils.hpp"
#include "Resource/GuidUtils.hpp"
#include "resource/ResourceTraits.hpp"
#include "resource/StaticResourceHandle.hpp"
#include "resource/ResourceRegistry.hpp"

#include "Core/ThreadSafeQueue.hpp"
#include "Core/ThreadPool.hpp"

#include "Audio/AudioSystem.hpp"

namespace Droplet
{
	/// @brief Represents all states that a resource can have.
	enum class ResourceState
	{
		Unloaded,
		Queued,
		LoadingAsync,
		Uploading,
		Ready,
		Failed
	};

    /// @brief Contains relevant information about a specific loaded resource.
    struct LiveResource
    {
        std::unique_ptr<IStaticResource> resource = nullptr;
        ResourceState state = ResourceState::Unloaded;
        StaticResourceType type = StaticResourceType::None;
        uint32_t refCount = 0;
        
        std::vector<std::function<void()>> loadCallbacks; // Called when resource hits state: Ready
        nlohmann::json loadedSettings = nlohmann::json::object(); // The load settings of the last load or reload dispatched
        bool reloadPending = false; // A reload started and has not finished yet
    };

    /// @brief The package sent back from a worker thread after a load operation has been completed.
    struct AsyncLoadResult
    {
        bool succeeded = true;
        
        GUID guid;
        IStaticResource* resource = nullptr;
        ResourceLoadFlag loadFlags;
    };

    /// @brief The package sent back from a worker thread after a register operation has been completed.
    struct AsyncRegisterResult
    {
        std::filesystem::path relAssetPath;
        std::filesystem::path absoluteMetaPath;
        std::vector<std::pair<StaticResourceType, std::string>> foundResources;
        bool succeeded = false;
        std::function<void(bool p_succeeded, const std::vector<MetaEntry>&)> onCompleteCallback = nullptr;
    };
    
    using AssetScannerFunc = std::vector<std::pair<StaticResourceType, std::string>>(*)(const std::filesystem::path &);

	/// @brief Universal resource manager class.
	class ResourceManager
	{
	public:
		/// @brief Retrieves the singleton instance of the resource manager.
		/// @return A reference to the resource manager singleton.
		[[nodiscard]] static ResourceManager &GetInstance()
		{
			static ResourceManager instance {};
			return instance;
		}

		ResourceManager(const ResourceManager &) = delete;

		/// @brief Copy assignment operator deleting itself
		/// @param ResourceManager
		ResourceManager &operator=(const ResourceManager &) = delete;


		/// @brief Initializes the resource manager for a specific root directory.
		/// @param p_rootDirectory The absolute path to the root directory containing all assets that the manager should 
		/// be able to load resources from.
		void Initialize(const std::filesystem::path &p_rootDirectory);

		/// @brief Should be called every frame. Processes the internal task queues.
		void Update();

		/// @brief Retrieves the root asset directory that the manager was initialized with.
		/// @return The root asset directory.
		std::filesystem::path GetRootDirectory() const;

		/// @brief Parses an asset file and generates a .meta file based on its internal resources (or updates an existing one).
		/// @param p_relAssetPath The path to the asset relative to the resource manager's root directory.
		/// @param p_onComplete Optional callback that is triggered when the register operation has completed. The callback is executed on the main thread.
		void RegisterAsset(const std::filesystem::path &p_relAssetPath, 
			std::function<void(bool p_success, const std::vector<MetaEntry>&)> p_onComplete = nullptr);

        /// @brief Loads a resource specified by a guid.
        /// @tparam T The resource type.
        /// @param p_guid The guid of the resource.
        /// @param p_onLoadCallback Callback invoked once the resource is ready. If the resource is already ready, it is invoked
        /// synchronously on the calling thread (after the internal lock is released). Otherwise it is invoked from Update() on the main thread.
        /// @return A handle to the resource. Make sure to check its validity before use.
        template<typename T>
        [[nodiscard]] StaticResourceHandle<T> LoadResource(GUID p_guid, std::function<void(StaticResourceHandle<T>)> p_onLoadCallback = nullptr)
        {
            static_assert(std::is_base_of_v<IStaticResource, T>, "T must inherit from IResource");
            assert(m_isInitialized && "ResourceManager is not initialized.");

            std::unique_lock<std::recursive_mutex> lock(m_mutex);
            std::function<void()> readyCallback;

            MetaEntry metaEntry;
            if (!m_registry.GetResourceMetaData(p_guid, metaEntry))
            {
                // Handle missing resource
                            // TODO: (LOGGING) Log this as a warning/error
                return StaticResourceHandle<T>(C_INVALID_GUID, this);
            }
            
            bool loadAsync = false;
            auto [it, wasInserted] = m_liveResources.try_emplace(p_guid);
            if (wasInserted)
            {
                // Resource was just created in-place -> Update its state
                it->second.state = ResourceState::LoadingAsync;
                if constexpr (std::is_same_v<T, SoundResource>) it->second.type = StaticResourceType::Sound;
                else it->second.type = ResourceTraits<T>::GetType();
                it->second.refCount = 0; // Incremented when handle is constructed
                loadAsync = true;
            }
            
            StaticResourceHandle<T> handle(p_guid, this);

			// Handle callback
			if (p_onLoadCallback)
			{
				if (it->second.state == ResourceState::Ready)
				{
					// Deferred until the lock is released so user code never runs under m_mutex
					readyCallback = [p_onLoadCallback, handle]()
					{
						p_onLoadCallback(handle);
					};
				}
				else if (it->second.state != ResourceState::Failed)
				{
					// Resource is not loaded and has not failed -> Store callback until loaded
					// Capture handle by value inside lambda to guarantee that ref count is >= 1
					it->second.loadCallbacks.push_back([p_onLoadCallback, handle]()
					{
						p_onLoadCallback(handle);
					});
				}
			}
			
			if (loadAsync)
			{
			    it->second.loadedSettings = metaEntry.loadSettings;
#ifdef _EDITOR
			    WatchAsset(metaEntry.relAssetPath);
#endif
			    if constexpr (std::is_same_v<T, SoundResource>)
			    {
			        DispatchSoundLoad(p_guid, metaEntry);
			    }
			    else
			    {
			        PushWorkerLoadTask<T>(p_guid, metaEntry);
			    }
			}
			
			lock.unlock();
			if (readyCallback) readyCallback();
			return handle;
		}

        /// @brief Retrieves a list of registered resources, optionally filtered by type.
        /// @param p_type The resource type to filter by. Default is None (this returns all resource types).
        /// @return A vector of pointers to the registered metadata entries.
        [[nodiscard]] std::vector<const MetaEntry *> GetRegisteredResources(StaticResourceType p_type = StaticResourceType::None) const;
        
        /// @brief Meta entry data for a specific resource.
        /// @param p_guid The GUID of the resource.
        /// @param[out] p_metaEntry The meta entry result.
        /// @return True if meta entry was found, else false.
        [[nodiscard]] bool GetResourceMetaEntry(const GUID p_guid, MetaEntry &p_metaEntry) const;

		/// @brief Meta entry data for a specific resource by its display name.
		/// @param p_resourceName The display name of the resource.
		/// @param[out] p_metaEntry The meta entry result.
		/// @return True if meta entry was found, else false.
		[[nodiscard]] bool GetResourceMetaEntry(const std::string &p_resourceName, MetaEntry &p_metaEntry) const;
		
		/// @brief Retrieves the schema descriptor for the load settings of a specific resource.
        /// @param p_type The resource type to get the schema for.
        /// @return A list of descriptors detailing the valid fields, types and values.
        [[nodiscard]] std::vector<MetaLoadSettings::Descriptor> GetSettingsSchema(StaticResourceType p_type) const;

		/// @brief Updated the meta entry for a specific resource and optionally triggers a hot-reload of that resource.
		/// @note This function will reject updates if the resource is currently being loaded or uploaded.
		/// @param p_guid The globally unique identifier of the resource.
		/// @param p_updatedEntry The modified metadata entry.
		/// @param hotReload If true, the resource is hot-reloaded from disk using the new meta entry settings.
		/// @return True if the entry was successfully updated and written to disk. False if resource was loading,
		/// uploading, or if GUID does not relate to any registered resource.
		bool UpdateMetaEntry(GUID p_guid, const MetaEntry& p_updatedEntry, bool hotReload = true);
 
		/// @brief Increments the reference count of a resource in the internal cache.
		/// @param p_guid The globally unique identifier of the resource.
		void IncrementRef(GUID p_guid);

		/// @brief Decrements the reference count of a resource in the internal cache.
		/// @param p_guid The globally unique identifier of the resource.
		void DecrementRef(GUID p_guid);

		/// @brief Retrieves the current reference count for a resource.
		/// @param p_guid The guid of the resource.
		/// @return The reference count.
		[[nodiscard]] std::uint32_t GetRef(GUID p_guid);

		/// @brief Queries the load state of a resource in the internal cache.
		/// @param p_guid The globally unique identifier of the resource.
		/// @return The state that the resource is currently in.
		[[nodiscard]] ResourceState GetState(GUID p_guid);

        /// @brief Registers a resource type, initializes its fallback instance and maps its load function.
        /// @note This function must be called during engine startup for every resource type the engine supports.
        /// @tparam T The resource class to register. Must inherit from IResource.
        template<typename T>
        void RegisterResourceType()
        {
            static_assert(std::is_base_of_v<IStaticResource, T>, "T must inherit from IResource.");
            
            m_fallbackResources[typeid(T)] = ResourceTraits<T>::CreateFallback(); // Create fallback resource
            
            StaticResourceType type = ResourceTraits<T>::GetType();
            m_loadDispatchers[type] = [this](GUID p_guid, MetaEntry p_metaEntry)
            {
                PushWorkerLoadTask<T>(p_guid, p_metaEntry);
            };
        }

		/// @brief Registers a scanner function to a list of extensions.
		/// @param p_extensions The list of file extensions the scanner supports.
		/// @param p_scanFunc The scanner function to be used for given file extensions.
		void RegisterAssetScanner(const std::vector<std::string> &p_extensions, AssetScannerFunc p_scanFunc);

		/// @brief Checks if the asset extension has a registered scanner. This function should be called before
		/// attempting to register an asset.
		/// @param p_path The path to the asset file.
		/// @return True if the file's extension has a scanner registered, otherwise false.
		[[nodiscard]] bool IsAssetSupported(const std::filesystem::path &p_path);

		/// @brief Gets the raw resource stored in the internal cache specified by a GUID. If the guid does not reference
		/// a registered resource, a fallback resource of the requested type will be returned instead.
		/// @tparam T The resource type.
		/// @param p_guid The globally unique identifier of the resource.
		/// @return The resource.
		template<typename T>
		T *GetResource(GUID p_guid)
		{
			assert(m_isInitialized && "AssetManager is not initialized.");
			
			std::lock_guard<std::recursive_mutex> lock(m_mutex);
			auto it = m_liveResources.find(p_guid);
		    
		    if constexpr (std::is_same_v<T, SoundResource>)
		    {
		        if (it == m_liveResources.end()) return nullptr;
		        return static_cast<T*>(it->second.resource.get());
		    }
		    
			if (it != m_liveResources.end() && it->second.state == ResourceState::Ready)
			{
				// Asset is ready to be used
				return static_cast<T*>(it->second.resource.get());
			}

			// Resource with guid was not found or is not ready -> hand over fallback for that resource type
			auto fallbackIt = m_fallbackResources.find(typeid(T));
			if (fallbackIt != m_fallbackResources.end())
			{
				return static_cast<T*>(fallbackIt->second.get());
			}
			
			return nullptr; // Worst case scenario return nullptr
		}

		/// @brief Forces a live resource to reload its data from disk.
		/// @note Does nothing while the resource is loading or uploading. Reload callbacks are invoked when the reload finishes.
		/// @param p_guid The globally unique identifier for the resource.
        void ReloadResource(GUID p_guid);

        /// @brief Registers a callback that is invoked on the main thread when a reload of any live resource finishes,
        ///        whether it succeeded or failed. Call GetState or GetResource to tell them apart.
        /// @param p_onReload Callback invoked with the resource GUID.
        void RegisterReloadCallback(std::function<void(GUID)> p_onReload);

        /// @brief How many times the resource has been reloaded; 0 if never. Bumped when a reload starts, and kept
        ///        after the resource is unloaded. Derived data can compare it to know when to rebuild.
        [[nodiscard]] std::uint64_t GetRevision(GUID p_guid) const;
		
		/// @brief Removes metadata and file of a resource
		/// @param p_guid The GUID of the resource to be removed
		/// @param p_forceRemove If false, it won't remove the resource metadata and file if its
		/// reference count is greater than zero. If true, the resource metadata and file will
		/// be removed regardless.
		void RemoveResourceMeta(const GUID p_guid, bool p_forceRemove = false);
    
    private:
        
        ResourceManager() = default;
        ~ResourceManager() = default;
        
        /// @brief Compiles a new set of meta entries for an asset based on previously known resources and what entries 
        /// were found in the asset file.
        /// @param p_relAssetPath The path to the asset file that the resource is stored in.
        /// @param p_foundResources The resources found in the asset file.
        /// @return The updated list of resources that should be listed for the asset.
        std::vector<MetaEntry> CompareAndCompileMetaData(const std::filesystem::path &p_relAssetPath, 
            const std::vector<std::pair<StaticResourceType, std::string>> &p_foundResources);

        /// @brief Pushes a load task to the worker thread pool.
        /// @tparam T The resource to load.
        /// @param p_guid The guid of the resource.
        /// @param p_metaEntry The meta entry of the resource.
        template<typename T>
        void PushWorkerLoadTask(GUID p_guid, MetaEntry p_metaEntry)
        {
            ThreadPool::GetInstance().PushTask([this, p_guid, p_metaEntry]()
            {
                std::filesystem::path absAssetPath = std::filesystem::absolute(m_rootDirectory) / p_metaEntry.relAssetPath;
                std::unique_ptr<T> loadedResource = ResourceTraits<T>::LoadCPU(absAssetPath, p_metaEntry.sourceName, p_metaEntry.loadSettings);
                                
                AsyncLoadResult res;
                res.succeeded = (loadedResource != nullptr);
                res.guid = p_guid;
                res.resource = loadedResource.release();
                res.loadFlags = p_metaEntry.loadFlags;
                                
                m_asyncLoadResults.Push(res);
            });
        }
        
        /// @brief Starts loading a sound through the AudioSystem. The result arrives through the load results queue.
        /// @param p_guid The guid of the sound.
        /// @param p_metaEntry The meta entry of the sound.
        void DispatchSoundLoad(GUID p_guid, const MetaEntry &p_metaEntry);

#ifdef _EDITOR
        /// @brief Records the current write times of an asset and its meta file, unless the asset is already watched.
        /// @note Called when a load or reload is dispatched, so a change made after that point is always picked up.
        void WatchAsset(const std::string &p_relAssetPath);

        /// @brief Checks the asset and meta files of the live resources for changes, and the load settings of the live
        ///        resources for differences from the ones they were loaded with. Changed resources are appended to p_changed.
        /// @note Called with m_mutex held. The changed resources must be reloaded after releasing it.
        void CollectChangedResources(std::vector<GUID> &p_changed);
#endif
        
        // Guards m_registry, m_liveResources, m_pendingSoundLoads, m_reloadCallbacks and the file watch state.
        // Lock order: MeshColliderManager -> this -> AudioSystem. User callbacks must run after releasing it.
        mutable std::recursive_mutex m_mutex;

        bool m_isInitialized = false;
        std::filesystem::path m_rootDirectory; // Absolute path to the root directory
        
        ResourceRegistry m_registry;
        std::unordered_map<GUID, LiveResource> m_liveResources;
        
        std::unordered_map<std::type_index, std::unique_ptr<IStaticResource>> m_fallbackResources;
        std::unordered_map<StaticResourceType, std::function<void(GUID, MetaEntry)>> m_loadDispatchers;
        std::unordered_map<std::string, AssetScannerFunc> m_assetScanners;
        
        ThreadSafeQueue<AsyncRegisterResult> m_asyncRegisterResults;
        ThreadSafeQueue<AsyncLoadResult> m_asyncLoadResults;
	    
	    std::unordered_map<GUID, SoundResource*> m_pendingSoundLoads;
	    std::vector<std::function<void(GUID)>> m_reloadCallbacks;
        std::unordered_map<GUID, std::uint64_t> m_revisions; ///< reloads per resource

#ifdef _EDITOR
        /// @brief The last write times seen for an asset and its meta file. An empty optional: the file was not found.
        struct WatchedFiles
        {
            std::optional<std::filesystem::file_time_type> assetTime;
            std::optional<std::filesystem::file_time_type> metaTime;
        };
        std::unordered_map<std::string, WatchedFiles> m_watchedAssets; ///< keyed by the asset's relative path
        std::chrono::steady_clock::time_point m_lastFileCheck {};
#endif
    };
}

#include "resource/StaticResourceHandle.inl" // Included here to avoid circular definitions


