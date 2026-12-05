/**
 * @file ViewPlan.cpp
 * @brief Render::PlanViews implementation: drawn cameras, render-target reads and loop breaking
 */
#include "Graphics/Render/ViewPlan.hpp"

#include <algorithm>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <utility>

using namespace Droplet;

namespace
{
    /// @brief Depth-first search over "view reads the target of view", collecting the reads that close a loop
    void FindLoopReads(
        const std::vector<Graphics::Render::ViewPlan>& plans,
        const std::unordered_map<GUID, std::uint32_t>& viewOfTarget,
        std::uint32_t viewIndex,
        std::vector<std::uint8_t>& visitState,
        // 0 not visited, 1 on the search path, 2 done
        std::vector<std::pair<std::uint32_t, GUID>>& loopReads)
    {
        visitState[viewIndex] = 1;
        for (const GUID readId : plans[viewIndex].readIds)
        {
            const std::uint32_t ownerIndex = viewOfTarget.at(readId);
            if (visitState[ownerIndex] == 1)
            {
                loopReads.emplace_back(viewIndex, readId);
            }
            else if (visitState[ownerIndex] == 0)
            {
                FindLoopReads(plans, viewOfTarget, ownerIndex, visitState, loopReads);
            }
        }
        visitState[viewIndex] = 2;
    }

    /// returns true if the camera's render target is valid
    bool HasValidTarget(const Common::CameraRenderData& camera)
    {
        return camera.target.id != C_INVALID_GUID && camera.target.extent.width != 0
               && camera.target.extent.height != 0;
    };
}

namespace Droplet::Graphics::Render
{
    std::vector<ViewPlan> PlanViews(const RenderWorld& world)
    {
        using Camera = Common::CameraRenderData;

        std::vector<ViewPlan> plans(world.cameras.size());

        // track cameras, ensuring a camera that is part of another camera's overlayTargets draws onto its target, in the order they are listed. Set prevents nesting, camera belongs to the first view that lists it
        std::unordered_set<GUID> listed;

        for (const Camera& camera : world.cameras) 
        {
          listed.insert(
            camera.overlayTargets.begin(),
            camera.overlayTargets.end());
        }

        /// position of camera in the draw stack
        struct StackPosition
        {
          std::uint32_t base;  ///< camera whose image is being drawn onto
          std::uint32_t order; ///< where in order, starting from 1
        };
        std::unordered_map<GUID, StackPosition> overlayOf;
        for (std::uint32_t cameraIndex = 0; cameraIndex < world.cameras.size();
             ++cameraIndex) 
        {
            const Camera& camera = world.cameras[cameraIndex];

            if (listed.contains(camera.target.id))
            {
                continue; // no nesting
            }

            for (std::uint32_t position = 0; position < camera.overlayTargets.size(); ++position)
            {
                const GUID overlay = camera.overlayTargets[position];
                if (overlay != C_INVALID_GUID && overlay != camera.target.id)
                {
                    overlayOf.try_emplace(overlay, StackPosition{ cameraIndex, position + 1 });
                }
            }
        }
        // only one writer per target, first camera that is not an overlay
        std::unordered_map<GUID, std::uint32_t> viewOfTarget;
        for (std::uint32_t cameraIndex = 0; cameraIndex < world.cameras.size(); ++cameraIndex)
        {
            const Camera& camera = world.cameras[cameraIndex];

            if (listed.contains(camera.target.id) || !HasValidTarget(camera))
            {
                continue;
            }

            plans[cameraIndex].drawn    = viewOfTarget.emplace(camera.target.id, cameraIndex).second;
            plans[cameraIndex].targetId = camera.target.id;
            plans[cameraIndex].sceneView = cameraIndex;
        }

        // overlay cameras draw onto their base camera's target, after it; not drawn while it is not
        for (std::uint32_t cameraIndex = 0; cameraIndex < world.cameras.size(); ++cameraIndex)
        {
            const auto position = overlayOf.find(world.cameras[cameraIndex].target.id);
            if (position == overlayOf.end() || !plans[position->second.base].drawn)
            {
                continue;
            }

            ViewPlan& plan = plans[cameraIndex];
            plan.drawn    = true;
            plan.layered  = true;
            plan.targetId = plans[position->second.base].targetId;
            plan.sceneView = position->second.base;
            plan.stackOrder = position->second.order;
        }

        // targets the views' objects show; one no camera draws this frame shows its last image (Prepare)
        for (std::uint32_t cameraIndex = 0; cameraIndex < world.cameras.size(); ++cameraIndex)
        {
            ViewPlan& plan = plans[cameraIndex];
            if (!plan.drawn)
            {
                continue; // skip cameras that aren't drawn
            }

            const GUID ownTarget = plan.targetId;
            for (const Common::RenderData& object : world.cameras[cameraIndex].renderData)
            {
                const GUID target = object.texData.GUID;
                if (!object.texData.isRenderTarget || !viewOfTarget.contains(target))
                {
                    continue;
                }
                if (target == ownTarget)
                {
                    plan.needsHistory = !plan.layered; // sees its own output, non-scene sees placeholder
                }
                else if (std::ranges::find(plan.readIds, target) == plan.readIds.end())
                {
                    plan.readIds.push_back(target);
                }
            }
        }

        // removing every read that closes a loop in a depth-first search leaves no loop
        std::vector<std::uint8_t> visitState(plans.size(), 0);
        std::vector<std::pair<std::uint32_t, GUID>> loopReads;
        for (std::uint32_t cameraIndex = 0; cameraIndex < plans.size(); ++cameraIndex)
        {
            if (plans[cameraIndex].drawn && visitState[cameraIndex] == 0)
            {
                FindLoopReads(plans, viewOfTarget, cameraIndex, visitState, loopReads);
            }
        }

        // resolve history reads for camera that needs another camera's target as a resource
        for (const auto& [readerIndex, targetId] : loopReads)
        {
            ViewPlan& reader = plans[readerIndex];
            std::erase(reader.readIds, targetId);
            reader.previousReadIds.push_back(targetId);
            plans[viewOfTarget.at(targetId)].needsHistory = true; // its target keeps last frame's copy
        }
        return plans;
    }
}
