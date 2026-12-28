#pragma once

#include "runtime/function/animation/animation_system.h"
#include "runtime/function/animation/skeleton.h"
#include "runtime/function/framework/component/component.h"
#include "runtime/resource/res_type/components/animation.h"

namespace Piccolo
{
    class MotorComponent;

    REFLECTION_TYPE(AnimationComponent)
    CLASS(AnimationComponent : public Component, WhiteListFields)
    {
        REFLECTION_BODY(AnimationComponent)

    public:
        static constexpr ComponentPhase phase = ComponentPhase::Animation;
        AnimationComponent() = default;

        bool validateResource() const override;
        void postLoadResource(std::weak_ptr<GObject> parent_object) override;

        void tick(float delta_time) override;

        const AnimationComponentRes& resource() const { return m_animation_res; }
        // Lua can toggle reflected fields at runtime without rebuilding the layer array.
        bool locomotionEnabled() const { return m_animation_res.locomotion && m_layers.size() == 3; }
        bool setBlend(BlendState state, bool locomotion, std::string& error);
        bool setMachine(AnimationMachine machine, std::string& error);
        bool setParameter(const std::string& name, float value);
        float parameter(const std::string& name) const;
        const auto& parameters() const { return m_parameters; }
        int currentState() const { return m_current; }
        int previousState() const { return m_previous; }
        float transitionProgress() const { return m_progress; }
        bool machineEnabled() const { return !m_animation_res.state_machine.states.empty(); }
        bool setLayerTiming(int index, float duration, float weight, float start);
        void setStartPosition(float phase);
        void setLocomotionRatio(float ratio);
        void resetPlayback();
        void setPaused(bool paused) { m_paused = paused; }
        bool paused() const { return m_paused; }
        void setPlaybackSpeed(float speed);
        float playbackSpeed() const { return m_speed; }
        void seek(float phase);
        void poseGesture(const std::shared_ptr<const AnimationClip>& clip, float phase);
        void soloLayer(int index);
        int soloLayer() const { return m_solo; }
        void previewGait(float gait);
        float gait() const { return m_gait; }
        const std::vector<AnimationLayer>& layers() const { return m_layers; }
        const AnimationResult& getResult() const { return m_result; }
        const Skeleton& getSkeleton() const { return m_skeleton; }
        uint64_t poseRevision() const { return m_pose_revision; }

    protected:
        META(Enable)
        AnimationComponentRes m_animation_res;

    private:
        // samplePose() is the only writer of m_layers[].gain, m_result and
        // m_pose_revision; every public setter mutates state and re-samples so
        // the mesh palette can never be stale after a mutation.
        void samplePose();
        void resetMachine();
        void advanceMachine(float dt, const MotorComponent* motor);
        // State machine: m_current/m_previous index m_animation_res.state_machine.states
        // (-1 = machine inactive); m_progress runs 0->1 across m_duration of a blend.
        int m_current {-1}, m_previous {-1};
        float m_progress {1.f}, m_duration {}, m_state_time {};
        bool m_grounded {true};
        std::map<std::string, float> m_parameters;
        void resetPhases();

        AnimationResult m_result;
        uint64_t m_pose_revision {0};
        bool m_paused {false};
        float m_speed {1.f};
        int m_solo {-1};
        bool m_manual_gait {false};
        Skeleton m_skeleton;
        std::vector<AnimationLayer> m_layers;
        float m_external_gait {0.f};
        float m_gait {0.f};
    };
} // namespace Piccolo
