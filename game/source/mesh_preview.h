#pragma once
#include "runtime/core/math/vector3.h"
#include "runtime/core/meta/json.h"
#include <imgui.h>
#include <vector>

namespace Narusaka
{
    class MeshPreview
    {
    public:
        bool ready() const { return !m_faces.empty(); }
        void clear() { m_faces.clear(); m_vertices.clear(); m_changed = true; }

    protected:
        bool loadFaces(const Json& result, size_t joints);
        void beginRaster(int width, int height);
        void rasterize(Piccolo::Vector3 a, Piccolo::Vector3 b, Piccolo::Vector3 c, unsigned color);
        void finishRaster();
        void paint(ImVec2 p, float density) const;
        struct Facet
        {
            size_t first, count, joint;
            Piccolo::Vector3 normal;
            unsigned pigment;
        };
        struct Pixel
        {
            float depth;
            unsigned color;
        };
        struct Span
        {
            int left, right, row;
            unsigned color;
        };
        std::vector<Piccolo::Vector3> m_vertices;
        std::vector<Facet> m_faces;
        std::vector<Pixel> m_pixels;
        std::vector<Span> m_spans;
        int m_width {}, m_height {};
        bool m_changed {true};
    };
}
