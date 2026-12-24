#pragma once

#include <memory>
#include <string>

namespace Piccolo
{
    class RenderCamera;
    class GObject;
    class StoryEditor
    {
    public:
        StoryEditor();
        ~StoryEditor();
        void open(const std::string& story_url);
        void focusDraft();
        void draw(const GObject* selected = nullptr, const RenderCamera* camera = nullptr);
        bool focused() const;
        bool modified() const;

    private:
        struct Studio;
        std::unique_ptr<Studio> m_studio;
    };
} // namespace Piccolo
