#pragma once

#include "runtime/function/navigation/resident_area.h"
#include <memory>
#include <string>
#include <vector>

struct ImVec2;
namespace Piccolo
{
    class Level;
    class StoryEditor;
    class GObject;
    class RenderCamera;

    class NavigationOverlay
    {
    public:
        void draw(const std::shared_ptr<Level>& level, const StoryEditor& story, const GObject* selected,
                  const RenderCamera& camera, ImVec2 start, ImVec2 size);
        bool contains(const std::string& name) const { return m_residents[name].is_object(); }

    private:
        struct Strip
        {
            float left, right, bottom, top, low, high;
            bool clear;
            bool along_x {false};
        };
        struct District
        {
            std::string name;
            Vector3 spawn;
            ResidentArea area;
            std::vector<Strip> strips;
        };
        std::weak_ptr<Level> m_level;
        Json m_residents, m_surfaces;
        std::vector<Strip> m_coverage;
        bool m_using_draft {};
        size_t m_revision {};
        std::vector<District> m_districts;
        std::string m_error;
    };
} // namespace Piccolo
