#pragma once

#include <memory>
#include <cstdint>

namespace Piccolo
{
    class WindowSystem;
    class RenderSystem;

    struct WindowUIInitInfo
    {
        std::shared_ptr<WindowSystem> window_system;
        std::shared_ptr<RenderSystem> render_system;
    };

    class WindowUI
    {
    public:
        virtual void initialize(WindowUIInitInfo init_info) = 0;
        virtual void preRender() = 0;

        // Valid for this frame only. Secondary platform windows sample the scene after submission.
        struct SceneTexture
        {
            uint64_t id {};
            uint32_t width {};
            uint32_t height {};
        };
        void setSceneTexture(SceneTexture texture) { m_scene_texture = texture; }

    protected:
        SceneTexture m_scene_texture;
    };
} // namespace Piccolo
