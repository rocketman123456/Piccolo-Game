#pragma once
#include "mesh_preview.h"

namespace Narusaka
{
    class BuildingPreview : public MeshPreview
    {
    public:
        bool load(const Json& result);
        void draw();
        void clear() { MeshPreview::clear(); m_floor = 0; m_yaw = .48f; m_pitch = .32f; }

    private:
        void project(int width, int height);
        float m_yaw {.48f}, m_pitch {.32f}, m_storey {};
        int m_floor {}, m_floors {};
    };
}
