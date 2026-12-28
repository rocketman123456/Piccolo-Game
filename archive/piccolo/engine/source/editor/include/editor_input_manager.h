#pragma once

#include "runtime/core/math/vector2.h"
#include "runtime/function/framework/object/object_id_allocator.h"

#include <array>
#include <optional>

namespace Piccolo
{
    enum class EditorAxisMode : int;

    class EditorInputManager
    {
    public:
        void initialize() { resetEditorCommand(); }
        void tick(float delta_time);
        void resetEditorCommand();

        // Called from the scene window for both docked and detached viewports.
        void handleSceneInput(Vector2 mouse, bool hovered);

        Vector2 getEngineWindowPos() const { return m_engine_window_pos; }
        Vector2 getEngineWindowSize() const { return m_engine_window_size; }
        float   getCameraSpeed() const { return m_camera_speed; }

        void setEngineWindowPos(Vector2 pos) { m_engine_window_pos = pos; }
        void setEngineWindowSize(Vector2 size) { m_engine_window_size = size; }
        void setCameraSpeed(float speed);

    private:
        void pickSceneObject(Vector2 uv);
        void releaseCamera();

        Vector2 m_engine_window_pos {};
        Vector2 m_engine_window_size {1280.f, 768.f};
        float   m_camera_speed {3.f};

        unsigned int           m_viewport_id {0};
        bool                   m_received_input {false};
        bool                   m_rotating_camera {false};
        std::array<bool, 6>    m_move_keys {};
        std::optional<Vector2> m_pending_pick;

        GObjectID      m_drag_object {k_invalid_gobject_id};
        EditorAxisMode m_drag_mode {};
        size_t         m_drag_axis {3};
    };
} // namespace Piccolo
