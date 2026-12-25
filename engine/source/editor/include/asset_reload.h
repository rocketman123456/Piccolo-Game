#pragma once

#include <string>
#include <vector>

namespace Piccolo
{
    class Level;
    // Run between frames. Rebinding published resources is not a scene authoring edit.
    std::string reloadSceneAssets(Level& level, const std::vector<std::string>& paths);
} // namespace Piccolo
