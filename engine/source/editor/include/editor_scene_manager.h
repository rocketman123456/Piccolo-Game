#pragma once

#include "editor/include/axis.h"

#include "runtime/core/math/transform.h"
#include "runtime/function/framework/object/object.h"
#include "runtime/function/render/render_object.h"

#include <functional>
#include <memory>

namespace Piccolo
{
    class RenderCamera;

    enum class EditorAxisMode : int
    {
        TranslateMode = 0,
        RotateMode = 1,
        ScaleMode = 2,
        Default = 3
    };

    class EditorSceneManager
    {
    public:
        void initialize();
        void tick(float delta_time);

        size_t updateCursorOnAxis(Vector2 cursor_uv, Vector2 game_engine_window_size);
        void drawSelectedEntityAxis();
        std::weak_ptr<GObject> getSelectedGObject() const;
        RenderEntity* getAxisMeshByType(EditorAxisMode axis_mode);
        void onGObjectSelected(GObjectID selected_gobject_id);
        bool onDeleteSelectedGObject();
        bool focusSelection();
        void applyTransform(const Transform& value);
        std::function<void(GObjectID, const Transform&, const Transform&)> onTransformEdited;

        void moveEntity(float     new_mouse_pos_x,
                        float     new_mouse_pos_y,
                        float     last_mouse_pos_x,
                        float     last_mouse_pos_y,
                        Vector2   engine_window_pos,
                        Vector2   engine_window_size,
                        size_t    cursor_on_axis,
                        Matrix4x4 model_matrix);

        void setEditorCamera(std::shared_ptr<RenderCamera> camera) { m_camera = camera; }
        void uploadAxisResource();
        size_t getGuidOfPickedMesh(const Vector2& picked_uv) const;
        std::shared_ptr<RenderCamera> getEditorCamera() const { return m_camera; }

        GObjectID getSelectedObjectID() const { return m_selected_gobject_id; }
        Matrix4x4 getSelectedObjectMatrix() const { return m_selected_object_matrix; }
        EditorAxisMode getEditorAxisMode() const { return m_axis_mode; }

        void setSelectedObjectID(GObjectID id) { onGObjectSelected(id); }
        void setSelectedObjectMatrix(Matrix4x4 matrix) { m_selected_object_matrix = matrix; }
        void setEditorAxisMode(EditorAxisMode mode);
        void setAxisHidden(bool hidden);
        bool axisHidden() const { return m_axis_hidden; }

    private:
        EditorTranslationAxis m_translation_axis;
        EditorRotationAxis    m_rotation_axis;
        EditorScaleAxis       m_scale_axis;

        GObjectID m_selected_gobject_id {k_invalid_gobject_id};
        Matrix4x4 m_selected_object_matrix {Matrix4x4::IDENTITY};

        EditorAxisMode m_axis_mode {EditorAxisMode::TranslateMode};
        std::shared_ptr<RenderCamera> m_camera;

        size_t m_selected_axis {3};
        bool   m_is_show_axis {false};
        bool   m_axis_hidden {false};
    };
} // namespace Piccolo
