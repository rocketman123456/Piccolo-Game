#pragma once

#include "runtime/core/meta/json.h"
#include "runtime/function/animation/animation_system.h"
#include "runtime/function/animation/skeleton.h"

#include <array>
#include <vector>

namespace Narusaka
{
    class PersonPreview
    {
    public:
        bool load(const Json& result);
        bool ready() const { return !m_faces.empty(); }
        void clear() { m_faces.clear(); }
        void draw(const char* name, int height);
        void focusHead(bool close);
        void selectMotion(int slot);

    private:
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
        void project(int width, int height, float scale, float baseline);
        void rasterize(Piccolo::Vector3 a, Piccolo::Vector3 b, Piccolo::Vector3 c, unsigned color);
        bool loadMotion(const Json& result);
        void drawPlayback();

        Piccolo::Skeleton m_rig;
        Piccolo::AnimationResult m_pose;
        std::vector<Piccolo::AnimationLayer> m_layers;
        std::array<float, 3> m_duration {};
        std::vector<Piccolo::Matrix4x4> m_matrices;
        std::vector<Piccolo::Vector3> m_vertices;
        std::vector<Facet> m_faces;
        std::vector<Pixel> m_pixels;
        std::vector<Span> m_spans;
        int m_width {}, m_height {};
        int m_slot {0};
        float m_phase {}, m_yaw {.24f}, m_scale {1.f};
        bool m_play {}, m_close {}, m_changed {true};
    };
} // namespace Narusaka
