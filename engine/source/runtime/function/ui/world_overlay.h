#pragma once
#include "runtime/core/math/math_headers.h"
#include <optional>

struct ImDrawList;
namespace Piccolo
{
    class AudioSystem;
    class RenderCamera;

    std::optional<Vector2> projectLabel(const Matrix4x4& vp, Vector3 world, Vector2 origin, Vector2 size);
    void drawSoundSources(ImDrawList& draw, const AudioSystem& audio, RenderCamera& camera,
                          Vector2 origin, Vector2 size);
}
