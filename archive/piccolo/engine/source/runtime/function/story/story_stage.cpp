#include "story_stage.h"
#include "story.h"
#include "runtime/core/base/macro.h"
#include "runtime/function/audio/audio_system.h"
#include "runtime/function/character/character.h"
#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/function/framework/component/motor/motor_component.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/render/render_system.h"
#include <algorithm>
#include <cmath>

namespace Piccolo
{
    namespace
    {
        Vector3 vector(const Json& xyz)
        {
            return {float(xyz[0].number_value()),float(xyz[1].number_value()),float(xyz[2].number_value())};
        }
    }

    StoryStage::~StoryStage() { reset(); }

    bool StoryStage::bind(const Level& level, const Json& definition, std::string& error)
    {
        reset();
        m_cast.clear();
        if (definition["timelines"].object_items().empty()) return true;
        auto hero = level.getCurrentActiveCharacter().lock();
        for (const auto& [id, object] : level.getAllGObjects())
        {
            if (hero && hero->getObjectID() == id)
                m_cast["$player"].object = object;
            else if (definition["residents"][object->getName()].is_object())
                m_cast[object->getName()].object = object;
        }
        for (const auto& [id, timeline] : definition["timelines"].object_items())
        {
            for (const auto& cue : timeline["cues"].array_items())
            {
                const auto& name = cue["actor"].string_value();
                if (name.empty()) continue;
                const auto actor = m_cast[name].object.lock();
                if (!actor || !actor->tryGetComponent(TransformComponent))
                {
                    error = "演出 " + id + " 找不到场景角色：" + name;
                    return false;
                }
                if (cue["type"].string_value() == "action")
                {
                    auto* anim = actor->tryGetComponent(AnimationComponent);
                    if (!anim || size_t(cue["layer"].int_value()) >= anim->layers().size())
                    {
                        error = "演出 " + id + " 的动作层不存在：" + name + " / " + cue["layer"].dump();
                        return false;
                    }
                }
            }
        }
        return true;
    }

    void StoryStage::camera(const StoryTimeline& timeline) const
    {
        const auto& shot = timeline.camera();
        if (!timeline.active() || !shot.is_object()) return;
        const auto eye = vector(shot["eye"]), target = vector(shot["target"]);
        const auto dir = target-eye;
        if (dir.squaredLength() < 1e-8f) return;
        const auto up = dir.crossProduct(Vector3::UNIT_Z).squaredLength() < 1e-8f ? Vector3::UNIT_Y : Vector3::UNIT_Z;
        CameraSwapData camera;
        camera.m_camera_type = RenderCameraType::Motor;
        camera.m_fov_x = float(shot["fov"].number_value());
        camera.m_view_matrix = Math::makeLookAtMatrix(eye,target,up);
        auto& swap = g_runtime_global_context.m_render_system->getSwapContext().getLogicSwapData();
        swap.m_camera_swap_data = std::move(camera);
    }

    void StoryStage::apply(const Level& level, StoryRuntime& story)
    {
        const auto& timeline = story.timeline();
        camera(timeline);
        for (auto& [name, role] : m_cast)
        {
            const auto& move = timeline.move(name);
            const auto& action = timeline.action(name);
            if (!move.is_object() && !action.is_object() && !role.directed) continue;
            auto actor = role.object.lock();
            if (!actor) continue;
            bool walking = false;
            if (move.is_object())
            {
                auto* transform = actor->tryGetComponent(TransformComponent);
                const auto position = transform->getPosition();
                const auto& previous = timeline.previousMove(name);
                const auto from = vector(previous.is_null() ? story.movementOrigin(name,position.x,position.y,position.z) : previous["to"]);
                const auto delta = vector(move["to"]) - from;
                const float t = std::clamp(float((timeline.time()-move["at"].number_value())/move["duration"].number_value()),0.f,1.f);
                const auto next = from + delta*t;
                const auto facing = delta.x*delta.x+delta.y*delta.y > .00001f ?
                    Quaternion(Radian(std::atan2(delta.x,-delta.y)),Vector3::UNIT_Z) : transform->getRotation();
                walking = t < 1 && delta.squaredLength() > .00001f;
                transform->setPosition(next);
                transform->setRotation(facing);
                // Commit both buffers before the next simulation step or a save in this frame.
                transform->tick(0);
                transform->setPosition(next);
                if (name == "$player")
                {
                    if (auto hero = level.getCurrentActiveCharacter().lock()) hero->setObject(actor);
                    if (auto* motor = actor->tryGetComponent(MotorComponent)) motor->resetMotion(next);
                }
            }
            auto* animation = actor->tryGetComponent(AnimationComponent);
            if (!animation) continue;
            if (timeline.active() && (action.is_object() || (walking && animation->locomotionEnabled())))
            {
                const int layer = action.is_object() ? action["layer"].int_value() : 1;
                const auto& cue = action.is_object() ? action : move;
                const auto elapsed = std::max(0.,timeline.time()-cue["at"].number_value());
                const double length = animation->resource().blend_state.blend_clip_file_length[layer];
                animation->setPaused(true);
                animation->soloLayer(layer);
                animation->seek(float(std::fmod(elapsed/length,1.)));
                role.directed = true;
            }
            else if (role.directed)
            {
                animation->resetPlayback();
                role.directed = false;
            }
        }
        const auto& audio = g_runtime_global_context.m_audio_system;
        if (audio && !timeline.sounds().empty())
        {
            m_audio = audio;
            m_voices.erase(std::remove_if(m_voices.begin(),m_voices.end(),[&](auto id){ return !audio->isPlaying(id); }),m_voices.end());
            for (const auto& cue : timeline.sounds())
            {
                std::optional<Vector3> position;
                if (cue["actor"].is_string())
                {
                    auto object = m_cast.at(cue["actor"].string_value()).object.lock();
                    if (!object) continue;
                    position = object->tryGetComponent(TransformComponent)->getPosition();
                }
                const float gain = cue["volume"].is_number() ? float(cue["volume"].number_value()) : 1.f;
                auto id = audio->play(cue["clip"].string_value(),false,gain,position);
                if (id) m_voices.push_back(id);
                else if (g_runtime_global_context.m_logger_system)
                    LOG_WARN("无法播放演出音效：{}", cue["clip"].string_value());
            }
        }
    }

    void StoryStage::reset()
    {
        if (auto audio = m_audio.lock())
            for (auto id : m_voices) audio->stop(id);
        m_voices.clear();
        for (auto& [name, role] : m_cast)
        {
            if (!role.directed) continue;
            if (auto actor = role.object.lock())
                if (auto* animation = actor->tryGetComponent(AnimationComponent)) animation->resetPlayback();
            role.directed = false;
        }
    }
}
