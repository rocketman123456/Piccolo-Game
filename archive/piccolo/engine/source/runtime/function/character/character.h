#pragma once

#include "runtime/core/math/transform.h"

#include "runtime/function/framework/component/camera/camera_component.h"
#include "runtime/function/framework/object/object.h"

#include <vector>

namespace Piccolo
{
    // Camera-side view of the player object: mirrors the object's committed pose and
    // owns the free-camera toggle, but never writes the transform itself (except the
    // one-frame rotation deferral below).
    class Character
    {
    public:
        Character(std::shared_ptr<GObject> character_object);

        GObjectID getObjectID() const;
        void      setObject(std::shared_ptr<GObject> gobject);
        std::weak_ptr<GObject> getObject() const { return m_character_object; }

        void setPosition(const Vector3& position) { m_position = position; }
        void setRotation(const Quaternion& rotation) { m_rotation = rotation; }

        const Vector3&    getPosition() const { return m_position; }
        const Quaternion& getRotation() const { return m_rotation; }

        // Reads input, applies the deferred rotation, then refreshes m_position from the motor.
        void tick(float delta_time);

    private:
        // Flips CameraComponent between free mode and its mode before the first toggle.
        void toggleFreeCamera();

        Vector3    m_position;
        Quaternion m_rotation;

        std::shared_ptr<GObject> m_character_object;

        // One-frame rotation deferral: written this frame, pushed to the transform next frame,
        // so the camera keeps last frame's orientation while the body turns.
        Quaternion m_rotation_buffer;
        bool       m_rotation_dirty {false};

        // Saved while free camera is active; restored on release.
        CameraMode m_original_camera_mode;
        bool       m_is_free_camera{false};
    };
} // namespace Piccolo