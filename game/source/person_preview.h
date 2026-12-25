#pragma once

#include "mesh_preview.h"
#include "runtime/function/animation/animation_system.h"
#include "runtime/function/animation/skeleton.h"

#include <array>
#include <vector>

namespace Narusaka
{
    class PersonPreview : public MeshPreview
    {
    public:
        bool load(const Json& result);
        void draw(const char* name, int height);
        void focusHead(bool close);
        void selectMotion(int slot);

    private:
        void project(int width, int height, float scale, float baseline);
        bool loadMotion(const Json& result);
        void drawPlayback();

        Piccolo::Skeleton m_rig;
        Piccolo::AnimationResult m_pose;
        std::vector<Piccolo::AnimationLayer> m_layers;
        std::array<float, 3> m_duration {};
        std::vector<Piccolo::Matrix4x4> m_matrices;
        int m_slot {0};
        float m_phase {}, m_yaw {.24f}, m_scale {1.f};
        bool m_animal {};
        float m_radius {}, m_top {};
        bool m_play {}, m_close {};
    };
} // namespace Narusaka
