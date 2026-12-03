/**
 * @file ViewPlan.cpp
 * @brief Render::PlanViews implementation: drawn cameras, render-target reads and loop breaking
 */
#include "Graphics/Render/ViewPlan.hpp"

#include <algorithm>
#include <cstdint>
#include <unordered_map>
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
        using Layer  = Common::CameraLayer;

        std::vector<ViewPlan> plans(world.cameras.size());

        // one writer per target: the first camera that draws into it
        std::unordered_map<GUID, std::uint32_t> viewOfTarget;
        for (std::uint32_t cameraIndex = 0; cameraIndex < world.cameras.size(); ++cameraIndex)
        {
            const Camera& camera = world.cameras[cameraIndex];

            if (camera.layer != Layer::Scene || !HasValidTarget(camera))
            {
                continue;
            }

            plans[cameraIndex].drawn    = viewOfTarget.emplace(camera.target.id, cameraIndex).second;
            plans[cameraIndex].targetId = camera.target.id;
            plans[cameraIndex].sceneView = cameraIndex;
        }

        // layers other than scene draw on top of scene, so scene has to go first
        // get all cameras that want to do scene rendering
        const auto scene = std::ranges::find_if(
            world.cameras,
            [&](const Camera& p_camera)
            {
                return p_camera.layer == Layer::Scene && HasValidTarget(p_camera);
            }
        );

        for (std::uint32_t cameraIndex = 0; cameraIndex < world.cameras.size(); ++cameraIndex)
        {
            const Camera& camera = world.cameras[cameraIndex];
            if (camera.layer == Layer::Scene)
            {
                continue;
            }

            const GUID onto = camera.layerTargetId != C_INVALID_GUID
                                  ? camera.layerTargetId
                                  : scene != world.cameras.end()
                                  ? scene->target.id
                                  : C_INVALID_GUID;

            if (!viewOfTarget.contains(onto))
            {
                continue;
            }

            ViewPlan& plan = plans[cameraIndex];
            plan.drawn    = true;
            plan.layered  = true;
            plan.targetId = onto;
            plan.sceneView = viewOfTarget.at(onto);
            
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
