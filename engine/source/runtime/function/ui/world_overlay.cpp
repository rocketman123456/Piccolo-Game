#include "world_overlay.h"
#include "runtime/function/audio/audio_system.h"
#include "runtime/function/render/render_camera.h"
#include <imgui.h>
#include <cmath>

namespace Piccolo
{
    std::optional<Vector2> projectLabel(const Matrix4x4& vp, Vector3 world, Vector2 origin, Vector2 size)
    {
        const auto p = vp * Vector4(world, 1.f);
        if (p.w <= .05f || p.z < 0 || p.z > p.w || std::abs(p.x) > p.w || std::abs(p.y) > p.w)
            return std::nullopt;
        return origin + Vector2((1+p.x/p.w)*size.x*.5f, (1+p.y/p.w)*size.y*.5f);
    }

    void drawSoundSources(ImDrawList& draw, const AudioSystem& audio, RenderCamera& camera,
                          Vector2 origin, Vector2 size)
    {
        if (!audio.soundCount()) return;
        const auto vp = camera.getPersProjMatrix() * camera.getViewMatrix();
        constexpr auto ink = IM_COL32(13,31,42,232), mint = IM_COL32(113,247,214,255);
        audio.visitActiveSources([&](const Vector3& position) {
            const auto tip = projectLabel(vp, position, origin, size);
            if (!tip) return;
            const float x = std::round(tip->x), y = std::round(tip->y)-18;
            draw.AddTriangleFilled({x-5,y+9}, {x+5,y+9}, {x,y+18}, mint);
            draw.AddCircleFilled({x,y}, 12, ink);
            draw.AddCircle({x,y}, 12, mint);
            draw.AddRectFilled({x-7,y-2.5f}, {x-3,y+2.5f}, mint);
            draw.AddQuadFilled({x-4,y-2.5f}, {x,y-6}, {x,y+6}, {x-4,y+2.5f}, mint);
            for (float radius : {4.f, 7.f})
            {
                draw.PathArcTo({x,y}, radius, -.76f, .76f, 8);
                draw.PathStroke(mint, 1.5f);
            }
        });
    }
}
