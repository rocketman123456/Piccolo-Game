#pragma once

#include <string>

namespace Piccolo
{
    class GObject;

    // One project-owned document type, reachable from Window, Hierarchy and Assets.
    class EditorAssetTool
    {
    public:
        virtual ~EditorAssetTool() = default;

        virtual const char* title() const = 0;
        virtual const char* assetType() const = 0;
        virtual bool supports(const GObject& object) const = 0;
        // Asset path, object definition, or empty for the project's default document.
        virtual void openAsset(const std::string& path) = 0;
        virtual void openInstance(const std::string& path, const std::string&) { openAsset(path); }

        bool visible() const { return m_visible; }
        void requestClose() { m_close_requested = m_visible; }
        virtual bool focused() const = 0;
        virtual bool dirty() const = 0;
        virtual void focusDraft() = 0;
        // A successful publish invalidates the editor's asset listing.
        virtual bool draw(unsigned int dock) = 0;
        virtual const char* publishMessage() const = 0;
        virtual bool previewReady() const { return false; }
        // A publisher that changes scene membership must request a reload between frames.
        virtual void setSceneContext(const std::string& url, bool busy) {}
        virtual bool reloadPublishedScene() const { return false; }

    protected:
        bool m_visible {};
        bool keepOpen(bool open)
        {
            const bool keep = open && !m_close_requested;
            m_close_requested = false;
            return keep;
        }

    private:
        bool m_close_requested {};
    };
} // namespace Piccolo
