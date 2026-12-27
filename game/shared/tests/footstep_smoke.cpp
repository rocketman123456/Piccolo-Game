#include "test_world.h"
#include "runtime/function/audio/audio_system.h"
#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/function/framework/component/audio/audio_source_component.h"
#include "runtime/function/framework/component/lua/lua_component.h"
#include "runtime/function/framework/component/motor/motor_component.h"
#include "runtime/function/render/render_debug_config.h"

#include <algorithm>
#include <array>
#include <cmath>

using namespace Piccolo;

static void check(bool ok, const char* message)
{
    if (!ok)
        throw std::runtime_error(message);
}

int main(int argc, char** argv)
{
    if (argc != 2)
        return 1;
    Narusaka::Tests::TestWorld world(argv[1]);
    auto& context = world.ctx;
    context.m_audio_system = std::make_shared<AudioSystem>(AudioSystem::Output::Offline);
    auto& audio = *context.m_audio_system;
    auto& level = *world.level;
    auto player = world.player->getObject().lock();
    auto* animation = player->tryGetComponent(AnimationComponent);
    auto* motor = player->tryGetComponent(MotorComponent);
    auto* source = player->tryGetComponent(AudioSourceComponent);
    auto* script = player->tryGetComponent(LuaComponent);
    check(animation && motor && source && script && !script->hasInteraction(), "Footsteps require a non-interaction script");
    const auto tick = [&](float dt = 1.f / 60.f) {
        level.tick(dt);
        context.m_render_system->getSwapContext().getLogicSwapData().m_game_object_resource_desc.reset();
    };
    auto key = [&](int code, int action) { context.m_input_system->onKey(code, 0, action, 0); };
    auto& debug = context.m_render_debug_config;
    debug = std::make_shared<RenderDebugConfig>();
    key(GLFW_KEY_F10, GLFW_PRESS);
    key(GLFW_KEY_F10, GLFW_REPEAT);
    key(GLFW_KEY_F10, GLFW_RELEASE);
    check(debug->sound_sources, "Sound debug shortcut must toggle once per press");
    key(GLFW_KEY_F10, GLFW_PRESS);
    check(!debug->sound_sources, "Cannot disable sound markers");
    auto hear = [&] {
        std::array<float, 8192> samples {};
        check(audio.mix(samples.data(), samples.size() / 2) &&
                  std::any_of(samples.begin(), samples.end(), [](float v) { return std::abs(v) > .001f; }),
              "Missing or silent footstep in offline mix");
        return samples;
    };
    tick();
    animation->seek(.99f);
    tick();
    check(!audio.isInitialized(), "Idle crossed a stride boundary and opened the mixer");
    key(GLFW_KEY_W, GLFW_PRESS);
    animation->seek(.49f);
    tick();
    check(source->isPlaying() && audio.soundCount() == 1, "No right step on walk contact");
    const auto right = hear();
    std::vector<Vector3> contacts;
    const auto capture = [&](const Vector3& point) { contacts.push_back(point); };
    audio.visitActiveSources(capture);
    tick();
    audio.visitActiveSources(capture);
    check(contacts.size() == 2 && contacts.front() == contacts.back() &&
          (world.player->getPosition()-contacts.front()).length() > .001f, "Footstep moved with the walker");
    source->stop();
    tick();
    check(!source->isPlaying(), "Repeated contact during stance");
    animation->seek(.99f);
    tick();
    check(source->isPlaying() && hear() != right, "Left step missing or same sample after wrap");
    source->stop();
    animation->setPaused(true);
    animation->seek(.49f);
    tick();
    check(!audio.soundCount(), "Paused scrub emitted a step");
    animation->setPaused(false);
    animation->setPlaybackSpeed(-1.f);
    animation->seek(.01f);
    tick();
    check(!audio.soundCount(), "Reverse playback emitted a step");
    animation->setPlaybackSpeed(1.f);
    key(GLFW_KEY_LEFT_SHIFT, GLFW_PRESS);
    for (int i = 0; i < 60; ++i)
        tick();
    source->stop();
    animation->seek(.36f);
    tick(.1f);
    check(animation->gait() > 1.9f && source->isPlaying(), "Sprint missed a contact between frames");
    hear();
    source->stop();
    animation->seek(.49f);
    key(GLFW_KEY_SPACE, GLFW_PRESS);
    tick();
    key(GLFW_KEY_SPACE, GLFW_RELEASE);
    check(!motor->isGrounded() && !audio.soundCount(), "Takeoff emitted a step");
    for (int i = 0; i < 60 && !motor->isGrounded(); ++i)
    {
        tick();
        if (!motor->isGrounded())
            check(!audio.soundCount(), "Airborne stride played a footstep");
    }
    check(motor->justLanded() && std::abs(world.player->getPosition().z) < .001f && source->isPlaying(), "Landing was silent");
    hear();
    source->stop();
    tick();
    check(!motor->justLanded() && !audio.soundCount(), "Landing was triggered twice");
    key(GLFW_KEY_W, GLFW_RELEASE);
    key(GLFW_KEY_LEFT_SHIFT, GLFW_RELEASE);
    for (int i = 0; i < 40; ++i)
        tick();
    source->stop();
    animation->seek(.49f);
    tick();
    check(!audio.soundCount(), "Stopped player still produces footsteps");
    int residents = 0;
    for (const auto& [id, object] : level.getAllGObjects())
    {
        auto* walk = object->tryGetComponent(AnimationComponent);
        if (!walk || object == player)
            continue;
        auto* residentSource = object->tryGetComponent(AudioSourceComponent);
        walk->setLocomotionRatio(1.f);
        walk->seek(.49f);
        tick(.05f);
        check(residentSource && residentSource->isPlaying(), "Resident walk did not trigger its own sound");
        ++residents;
    }
    check(residents > 0 && audio.soundCount() == residents, "Resident sources interrupted one another");
    g_is_editor_mode = true;
    g_editor_tick_component_types.insert("AnimationComponent");
    tick();
    for (const auto& [id, object] : level.getAllGObjects())
    {
        if (auto* walk = object->tryGetComponent(AnimationComponent))
        {
            walk->setLocomotionRatio(1.f);
            walk->seek(.49f);
        }
    }
    tick();
    check(!audio.soundCount(), "Preview retained or restarted footsteps");
}
