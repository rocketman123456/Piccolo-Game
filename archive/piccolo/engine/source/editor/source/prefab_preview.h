#pragma once

#include "preview_image.h"
#include "runtime/core/math/vector3.h"
#include "runtime/core/meta/json.h"
#include <vector>

namespace Piccolo
{
    class AssetManager;

    class PrefabPreview
    {
    public:
        void draw(const Json& resolved, const AssetManager& assets);
        void invalidate() { m_meshes = {}; }
    private:
        void load(const AssetManager& assets);
        void rasterize();
        struct Triangle { size_t a, b, c; };
        static constexpr int size = 240;
        std::vector<Vector3> m_points, m_projected;
        std::vector<Triangle> m_faces;
        std::vector<ImU32> m_pixels;
        std::vector<float> m_depth;
        PreviewImage m_image;
        Json m_meshes, m_transform;
        std::string m_error;
        float m_yaw {.45f}, m_pitch {.2f};
        bool m_dirty {}, m_upload {};
    };
}
