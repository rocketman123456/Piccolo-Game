#pragma once

namespace Piccolo
{
    class RenderDebugConfig
    {
    public:
        enum class Collisions { Off, Wireframe, Solid };
        Collisions collisions {Collisions::Off};

        struct Animation
        {
            bool show_skeleton = false;
            bool show_bone_name = false;
        };
        struct Camera
        {
            bool show_runtime_info = false;
        };
        struct GameObject
        {
            bool show_bounding_box = false;
        };

        Animation animation;
        Camera camera;
        GameObject gameObject;
    };
}