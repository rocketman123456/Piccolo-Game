#pragma once

#include "runtime/function/framework/component/component.h"

#include "runtime/resource/res_type/components/mesh.h"

#include "runtime/function/render/render_object.h"

#include <vector>

namespace Piccolo
{
    class RenderSwapContext;

    REFLECTION_TYPE(MeshComponent)
    CLASS(MeshComponent : public Component, WhiteListFields)
    {
        REFLECTION_BODY(MeshComponent)
    public:
        static constexpr bool requires_transform = true;
        static constexpr ComponentPhase phase = ComponentPhase::Render;
        MeshComponent() {};

        bool validateResource() const override;
        void postLoadResource(std::weak_ptr<GObject> parent_object) override;

        const std::vector<GameObjectPartDesc>& getRawMeshes() const { return m_raw_meshes; }

        void tick(float delta_time) override;
        void setVisible(bool visible) { m_visible = visible; }
        bool isVisible() const { return m_visible; }
        bool fadesWhenObstructing() const { return m_fade_when_obstructing; }

    private:
        bool m_visible {true};
        bool m_submitted {false};
        uint64_t m_pose_revision {0};

        META(Enable)
        bool m_fade_when_obstructing {false};

        META(Enable)
        MeshComponentRes m_mesh_res;

        std::vector<GameObjectPartDesc> m_raw_meshes;
    };
} // namespace Piccolo
