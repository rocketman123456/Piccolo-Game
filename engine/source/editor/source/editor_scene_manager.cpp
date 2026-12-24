#include "editor/include/editor_scene_manager.h"

#include "editor/include/editor_global_context.h"
#include "runtime/engine.h"
#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/world/world_manager.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/render/render_camera.h"
#include "runtime/function/render/render_system.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace Piccolo
{
    void EditorSceneManager::initialize() {}

    void EditorSceneManager::tick(float)
    {
        if (m_selected_gobject_id != k_invalid_gobject_id && getSelectedGObject().expired())
            onGObjectSelected(k_invalid_gobject_id);
    }

    size_t EditorSceneManager::updateCursorOnAxis(Vector2 cursor_uv, Vector2 window_size)
    {
        const auto* axis = getAxisMeshByType(m_axis_mode);
        if (!m_is_show_axis || !axis || !m_camera || window_size.x <= 0.f || window_size.y <= 0.f)
            return 3;

        // Hit-test the projected shafts and rings with a tolerance in logical pixels.
        // This also works when a ray through the cursor is parallel to an axis plane.
        const auto matrix = m_camera->getPersProjMatrix() * m_camera->getLookAtMatrix() * axis->m_model_matrix;
        auto project = [&](const Vector3& point) -> std::optional<Vector2> {
            const Vector4 clip = matrix * Vector4(point, 1.f);
            if (clip.w <= 0.001f)
                return std::nullopt;
            return Vector2(clip.x / clip.w + 1.f, clip.y / clip.w + 1.f) * 0.5f * window_size;
        };

        const Vector2 mouse = cursor_uv * window_size;
        float closest = 8.f * 8.f;
        size_t hit = 3;
        auto testSegment = [&](size_t index, const std::optional<Vector2>& start, const std::optional<Vector2>& end) {
            if (!start || !end)
                return;
            const Vector2 segment = *end - *start;
            const float length_sq = segment.squaredLength();
            if (length_sq < 0.0001f)
                return;
            const float t = std::clamp((mouse - *start).dotProduct(segment) / length_sq, 0.f, 1.f);
            const float distance_sq = (mouse - (*start + segment * t)).squaredLength();
            if (distance_sq < closest)
            {
                closest = distance_sq;
                hit = index;
            }
        };

        for (size_t i = 0; i < 3; ++i)
        {
            Vector3 direction = Vector3::ZERO;
            if (m_axis_mode == EditorAxisMode::RotateMode)
            {
                // The rotation mesh spans radii 0.9 to 1.0 in its local plane.
                constexpr int segments = 48;
                direction[(i + 1) % 3] = 0.95f;
                auto previous = project(direction);
                for (int step = 1; step <= segments; ++step)
                {
                    const float angle = Math_TWO_PI * step / segments;
                    direction[(i + 1) % 3] = 0.95f * std::cos(angle);
                    direction[(i + 2) % 3] = 0.95f * std::sin(angle);
                    auto next = project(direction);
                    testSegment(i, previous, next);
                    previous = next;
                }
            }
            else
            {
                direction[i] = 1.f;
                const float length = m_axis_mode == EditorAxisMode::TranslateMode ? 1.9f : 1.6f;
                testSegment(i, project(direction * 0.1f), project(direction * length));
            }
        }

        if (m_selected_axis != hit)
        {
            m_selected_axis = hit;
            g_editor_global_context.m_render_system->setSelectedAxis(hit);
        }
        return hit;
    }

    RenderEntity* EditorSceneManager::getAxisMeshByType(EditorAxisMode mode)
    {
        switch (mode)
        {
            case EditorAxisMode::TranslateMode: return &m_translation_axis;
            case EditorAxisMode::RotateMode: return &m_rotation_axis;
            case EditorAxisMode::ScaleMode: return &m_scale_axis;
            default: return nullptr;
        }
    }

    void EditorSceneManager::setAxisHidden(bool hidden)
    {
        m_axis_hidden = hidden;
        m_selected_axis = 3;
        g_editor_global_context.m_render_system->setSelectedAxis(m_selected_axis);
        drawSelectedEntityAxis();
    }

    void EditorSceneManager::setEditorAxisMode(EditorAxisMode mode)
    {
        if (m_axis_mode == mode && !m_axis_hidden)
            return;
        m_axis_mode = mode;
        setAxisHidden(false);
    }

    void EditorSceneManager::drawSelectedEntityAxis()
    {
        const auto object = getSelectedGObject().lock();
        const auto* pose = object ? object->tryGetComponentConst(TransformComponent) : nullptr;
        auto* axis = getAxisMeshByType(m_axis_mode);
        m_is_show_axis = g_is_editor_mode && !m_axis_hidden && pose && axis;
        m_selected_object_matrix = pose ? pose->getAuthoredTransform().getMatrix() : Matrix4x4::IDENTITY;
        if (!m_is_show_axis)
        {
            g_editor_global_context.m_render_system->setVisibleAxis(std::nullopt);
            return;
        }

        const auto& transform = pose->getAuthoredTransform();
        axis->m_model_matrix = Matrix4x4::getTrans(transform.m_position);
        if (m_axis_mode == EditorAxisMode::ScaleMode)
            axis->m_model_matrix = axis->m_model_matrix * Matrix4x4(transform.m_rotation);
        g_editor_global_context.m_render_system->setVisibleAxis(*axis);
    }

    std::weak_ptr<GObject> EditorSceneManager::getSelectedGObject() const
    {
        if (m_selected_gobject_id != k_invalid_gobject_id)
            if (auto level = g_runtime_global_context.m_world_manager->getCurrentActiveLevel().lock())
                return level->getGObjectByID(m_selected_gobject_id);
        return {};
    }

    void EditorSceneManager::onGObjectSelected(GObjectID id)
    {
        if (id == m_selected_gobject_id)
            return;
        if (g_is_editor_mode)
            if (auto previous = getSelectedGObject().lock())
                if (auto* animation = previous->tryGetComponent(AnimationComponent))
                    animation->resetPlayback();
        m_selected_gobject_id = id;
        if (getSelectedGObject().expired())
            m_selected_gobject_id = k_invalid_gobject_id;
        setAxisHidden(false);
    }

    bool EditorSceneManager::onDeleteSelectedGObject()
    {
        auto level = g_runtime_global_context.m_world_manager->getCurrentActiveLevel().lock();
        if (!g_is_editor_mode || !level || !level->deleteGObjectByID(m_selected_gobject_id))
            return false;

        onGObjectSelected(k_invalid_gobject_id);
        return true;
    }

    bool EditorSceneManager::focusSelection()
    {
        const auto object = getSelectedGObject().lock();
        if (!g_is_editor_mode || !object || !m_camera)
            return false;

        Vector3 target;
        float distance = 3.f;
        const Vector3 forward = m_camera->forward();
        if (auto bounds = g_editor_global_context.m_render_system->getObjectWorldBounds(object->getID()))
        {
            // Keep the current viewing direction. Fit every world-space corner in
            // both viewport dimensions, allowing some space around the silhouette.
            target = bounds->getCenter();
            const Vector3 extent = bounds->getHalfExtent();
            const auto fov = m_camera->getFOV();
            const float tan_x = std::tan(Math::degreesToRadians(std::max(1.f, fov.x) * 0.5f));
            const float tan_y = std::tan(Math::degreesToRadians(std::max(1.f, fov.y) * 0.5f));
            for (int corner = 0; corner < 8; ++corner)
            {
                const Vector3 offset((corner & 1) ? extent.x : -extent.x,
                                     (corner & 2) ? extent.y : -extent.y,
                                     (corner & 4) ? extent.z : -extent.z);
                const float x = std::abs(offset.dotProduct(m_camera->right())) / tan_x;
                const float y = std::abs(offset.dotProduct(m_camera->up())) / tan_y;
                distance = std::max(distance, 1.15f * std::max(x, y) - offset.dotProduct(forward) + 0.2f);
            }
        }
        else if (const auto* pose = object->tryGetComponentConst(TransformComponent))
            target = pose->getAuthoredTransform().m_position;
        else
            return false;

        m_camera->move(target - forward * distance - m_camera->position());
        return true;
    }

    void EditorSceneManager::applyTransform(const Transform& value)
    {
        const auto object = getSelectedGObject().lock();
        auto* pose = object ? object->tryGetComponent(TransformComponent) : nullptr;
        if (!g_is_editor_mode || !pose)
            return;

        const Transform before = pose->getAuthoredTransform();
        Transform after = value;
        const float rotation_length = after.m_rotation.length();
        if (!std::isfinite(after.m_position.squaredLength()) || !std::isfinite(after.m_scale.squaredLength()) ||
            !std::isfinite(rotation_length) || rotation_length < 0.0001f)
            return;
        if (after.m_rotation != before.m_rotation && std::abs(rotation_length - 1.f) > 0.00001f)
            after.m_rotation.normalise();
        if (after.m_scale != before.m_scale)
        {
            // Physics shapes require positive extents. Visual meshes can be mirrored.
            const bool rigid = object->hasComponent("RigidBodyComponent");
            for (int i = 0; i < 3; ++i)
            {
                float& scale = after.m_scale[i];
                if (scale != before.m_scale[i])
                    scale = rigid ? std::max(scale, 0.001f) : std::copysign(std::max(std::abs(scale), 0.001f), scale);
            }
        }

        if (before.m_position == after.m_position && before.m_rotation == after.m_rotation &&
            before.m_scale == after.m_scale)
            return;
        if (before.m_position != after.m_position)
            pose->setPosition(after.m_position);
        if (before.m_rotation != after.m_rotation)
            pose->setRotation(after.m_rotation);
        if (before.m_scale != after.m_scale)
            pose->setScale(after.m_scale);
        drawSelectedEntityAxis();
        if (onTransformEdited)
            onTransformEdited(m_selected_gobject_id, before, after);
    }

    void EditorSceneManager::moveEntity(float     new_mouse_pos_x,
                                        float     new_mouse_pos_y,
                                        float     last_mouse_pos_x,
                                        float     last_mouse_pos_y,
                                        Vector2   engine_window_pos,
                                        Vector2   engine_window_size,
                                        size_t    cursor_on_axis,
                                        Matrix4x4 model_matrix)
    {
        const auto object = getSelectedGObject().lock();
        const auto* pose = object ? object->tryGetComponentConst(TransformComponent) : nullptr;
        if (!g_is_editor_mode || !pose || !m_camera || !m_is_show_axis || cursor_on_axis >= 3)
            return;

        Transform next = pose->getAuthoredTransform();
        const auto view_proj = m_camera->getPersProjMatrix() * m_camera->getLookAtMatrix();
        const auto clip = view_proj * Vector4(model_matrix.getTrans(), 1.f);
        if (clip.w <= 0.001f)
            return;
        const Vector2 ndc(clip.x / clip.w, clip.y / clip.w);
        const Vector2 current(new_mouse_pos_x, new_mouse_pos_y);
        const Vector2 previous(last_mouse_pos_x, last_mouse_pos_y);
        Vector3 axis = Vector3::ZERO;
        axis[cursor_on_axis] = 1.f;

        if (m_axis_mode == EditorAxisMode::RotateMode)
        {
            const Vector2 center = engine_window_pos + (ndc + Vector2(1.f)) * 0.5f * engine_window_size;
            const Vector2 a = previous - center;
            const Vector2 b = current - center;
            if (a.squaredLength() < 1.f || b.squaredLength() < 1.f)
                return;
            float angle = std::atan2(a.x * b.y - a.y * b.x, a.dotProduct(b));
            if (m_camera->forward().dotProduct(axis) < 0.f)
                angle = -angle;
            next.m_rotation = Quaternion(Radian(angle), axis) * next.m_rotation;
            next.m_rotation.normalise();
        }
        else
        {
            if (m_axis_mode == EditorAxisMode::ScaleMode)
                axis = next.m_rotation * axis;

            // Derivative of perspective division at the pivot, in pixels per world unit.
            const Vector4 slope = view_proj * Vector4(axis, 0.f);
            const Vector2 screen_axis = (Vector2(slope.x, slope.y) - ndc * slope.w) * engine_window_size *
                                        (0.5f / clip.w);
            if (screen_axis.squaredLength() < 1.f)
                return;
            const float amount = (current - previous).dotProduct(screen_axis) / screen_axis.squaredLength();
            if (m_axis_mode == EditorAxisMode::TranslateMode)
                next.m_position += axis * amount;
            else if (m_axis_mode == EditorAxisMode::ScaleMode)
                next.m_scale[cursor_on_axis] += amount / 1.6f;
        }
        applyTransform(next);
    }

    void EditorSceneManager::uploadAxisResource()
    {
        auto& instance_id_allocator   = g_editor_global_context.m_render_system->getGOInstanceIdAllocator();
        auto& mesh_asset_id_allocator = g_editor_global_context.m_render_system->getMeshAssetIdAllocator();

        // assign some value that won't be used by other game objects
        {
            GameObjectPartId axis_instance_id = {0xFFAA, 0xFFAA};
            MeshSourceDesc   mesh_source_desc = {"%%translation_axis%%"};

            m_translation_axis.m_instance_id   = instance_id_allocator.allocGuid(axis_instance_id);
            m_translation_axis.m_mesh_asset_id = mesh_asset_id_allocator.allocGuid(mesh_source_desc);
        }

        {
            GameObjectPartId axis_instance_id = {0xFFBB, 0xFFBB};
            MeshSourceDesc   mesh_source_desc = {"%%rotate_axis%%"};

            m_rotation_axis.m_instance_id   = instance_id_allocator.allocGuid(axis_instance_id);
            m_rotation_axis.m_mesh_asset_id = mesh_asset_id_allocator.allocGuid(mesh_source_desc);
        }

        {
            GameObjectPartId axis_instance_id = {0xFFCC, 0xFFCC};
            MeshSourceDesc   mesh_source_desc = {"%%scale_axis%%"};

            m_scale_axis.m_instance_id   = instance_id_allocator.allocGuid(axis_instance_id);
            m_scale_axis.m_mesh_asset_id = mesh_asset_id_allocator.allocGuid(mesh_source_desc);
        }

        g_editor_global_context.m_render_system->createAxis(
            {m_translation_axis, m_rotation_axis, m_scale_axis},
            {m_translation_axis.m_mesh_data, m_rotation_axis.m_mesh_data, m_scale_axis.m_mesh_data});
    }

    size_t EditorSceneManager::getGuidOfPickedMesh(const Vector2& picked_uv) const
    {
        return g_editor_global_context.m_render_system->getGuidOfPickedMesh(picked_uv);
    }
} // namespace Piccolo
