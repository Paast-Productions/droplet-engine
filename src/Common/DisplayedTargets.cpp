/**
 * @file DisplayedTargets.cpp
 * @brief Where each render target is shown on screen
 */
#include <Common/DisplayedTargets.hpp>

#include <unordered_map>

using namespace Droplet;
using namespace Droplet::Common;

namespace
{
    std::unordered_map<GUID, ScreenRect> &Rects()
    {
        static std::unordered_map<GUID, ScreenRect> rects;
        return rects;
    }
}

void DisplayedTargets::Clear()
{
    Rects().clear();
}

void DisplayedTargets::Show(GUID p_target, ScreenRect p_rect)
{
    Rects().insert_or_assign(p_target, p_rect);
}

std::optional<ScreenRect> DisplayedTargets::Find(GUID p_target)
{
    const auto found = Rects().find(p_target);
    if (found == Rects().end())
    {
        return std::nullopt;
    }
    return found->second;
}
