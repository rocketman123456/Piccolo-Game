#pragma once

#include "runtime/core/meta/json.h"
#include <memory>
#include <string>

namespace Piccolo
{
    class RenderCamera;
    class GObject;
    class Level;
    class StoryEditor
    {
    public:
        StoryEditor();
        ~StoryEditor();
        enum class Workspace { Story, Resources };
        static constexpr const char* title(Workspace workspace)
        {
            return workspace == Workspace::Story ? "Story Studio" : "Story Resources";
        }
        bool visible(Workspace workspace) const;
        void requestClose(Workspace workspace);
        void open(const std::string& story_url, Workspace workspace = Workspace::Story);
        void focusDraft();
        void resetProject(const std::string& storyUrl);
        void draw(const GObject* selected = nullptr, const RenderCamera* camera = nullptr);
        bool focused() const;
        bool modified() const;
        const Json* residentDraft(const std::string& url) const;
        bool pickingAnchor(const std::string& url) const;
        void drawAnchors(const Level& level, const RenderCamera& camera, float x, float y, float w, float h, bool hovered);

    private:
        struct Studio;
        std::unique_ptr<Studio> m_studio;
    };
} // namespace Piccolo
