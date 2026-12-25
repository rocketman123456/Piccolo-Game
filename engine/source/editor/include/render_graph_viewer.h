#pragma once

#include "runtime/core/meta/json.h"
#include <imgui.h>
#include <filesystem>
#include <string>

namespace Piccolo
{
    class RenderSystem;

    class RenderGraphViewer
    {
    public:
        bool visible {};
        bool focused() const { return visible && m_focused; }
        bool profiling() const { return visible && m_live && m_active; }
        // File snapshots and the live pipeline share the same inspection surface.
        bool load(const std::filesystem::path& path);
        void draw(RenderSystem& render, unsigned dock, const std::filesystem::path& root);

    private:
        void selectGraph(const std::string& key);
        void drawPlan(const Json& graph);
        void drawPass(const Json& graph);
        void drawAttachments(const Json& graph);
        void drawBarriers(const Json& graph);
        void drawInfo();

        Json m_snapshot;
        std::string m_key {"camera"}, m_message;
        std::string m_file {"render-graph.json"};
        double m_next_capture {};
        int m_pass {}, m_slot {-1};
        bool m_focused {}, m_active {}, m_live {true}, m_sync {}, m_fit {true};
        float m_zoom {1};
        ImVec2 m_pan {};
    };
}
