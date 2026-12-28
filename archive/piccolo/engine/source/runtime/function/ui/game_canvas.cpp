#include "game_canvas.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/render/render_system.h"
#include "runtime/function/ui/ui_font.h"
#include <cfloat>
#include <imgui.h>

namespace Piccolo
{
    namespace
    {
        ImVec2 point(Vector2 p) { return {p.x, p.y}; }
        ImDrawList& overlay() { return *ImGui::GetForegroundDrawList(); }
        static_assert(rgba(1, 2, 3, 4) == IM_COL32(1, 2, 3, 4));
    }

    void GameCanvas::initialize(WindowUI& ui, const WindowUIInitInfo& info, float textSize)
    {
        ImGui::CreateContext();
        ImGui::GetIO().IniFilename = nullptr;
        loadUIFont(*g_runtime_global_context.m_config_manager, textSize);
        info.render_system->initializeUIRenderBackend(&ui);
    }

    Vector2 GameCanvas::displaySize()
    {
        const auto s = ImGui::GetIO().DisplaySize;
        return {s.x, s.y};
    }

    Vector2 GameCanvas::pointerPosition()
    {
        const auto point = ImGui::GetIO().MousePos;
        return {point.x, point.y};
    }

    float GameCanvas::fontSize() const { return ImGui::GetFontSize(); }

    Vector2 GameCanvas::measure(std::string_view text, float wrap, float size) const
    {
        if (text.empty()) return {};
        const auto s = ImGui::GetFont()->CalcTextSizeA(size > 0 ? size : fontSize(), FLT_MAX, wrap,
                                                       text.data(), text.data() + text.size());
        return {s.x, s.y};
    }

    void GameCanvas::text(Vector2 at, UIColor color, std::string_view value, float wrap, float size) const
    {
        if (!value.empty())
            overlay().AddText(nullptr, size, point(at), color, value.data(), value.data() + value.size(), wrap);
    }

    void GameCanvas::fill(Vector2 min, Vector2 max, UIColor color, float rounding) const
    {
        overlay().AddRectFilled(point(min), point(max), color, rounding);
    }
    void GameCanvas::outline(Vector2 min, Vector2 max, UIColor color) const
    {
        overlay().AddRect(point(min), point(max), color);
    }
    void GameCanvas::circle(Vector2 center, float radius, UIColor color, float thickness) const
    {
        if (thickness > 0) overlay().AddCircle(point(center), radius, color, 16, thickness);
        else overlay().AddCircleFilled(point(center), radius, color, 12);
    }
    void GameCanvas::triangle(Vector2 a, Vector2 b, Vector2 c, UIColor color) const
    {
        overlay().AddTriangleFilled(point(a), point(b), point(c), color);
    }
    void GameCanvas::quad(Vector2 a, Vector2 b, Vector2 c, Vector2 d, UIColor color) const
    {
        overlay().AddQuadFilled(point(a), point(b), point(c), point(d), color);
    }
    GameCanvas::Clip::Clip(Vector2 min, Vector2 max) { overlay().PushClipRect(point(min), point(max), true); }
    GameCanvas::Clip::~Clip() { overlay().PopClipRect(); }
}
