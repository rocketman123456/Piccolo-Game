#include "audio_fixture.h"
#include "runtime/core/base/macro.h"
#include "runtime/core/meta/reflection/reflection_register.h"
#include "runtime/engine.h"
#include "runtime/function/audio/audio_system.h"
#include "runtime/function/framework/component/audio/audio_source_component.h"
#include "runtime/function/framework/component/lua/lua_component.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/object/object.h"
#include "runtime/function/framework/world/world_manager.h"
#include "runtime/function/input/input_system.h"
#include "runtime/function/physics/physics_manager.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/config_manager/config_manager.h"

#include <GLFW/glfw3.h>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <string>

using namespace Piccolo;
namespace fs = std::filesystem;

namespace
{
    void check(bool condition, const char* message)
    {
        if (!condition)
            throw std::runtime_error(message);
    }

    void writeFixture(const fs::path& root)
    {
        writeTone(root / "tone.wav");
        std::ofstream(root / "test.ini") << "BinaryRootFolder=.\nDefaultWorld=test.world.json\n";
        fs::create_directories(root / "asset/level");
        std::ofstream(root / "test.world.json") << R"({"default_level_url":"asset/level/test.level.json"})";
        std::ofstream(root / "play.lua") << "function on_interact(id, open) play_clip('tone.wav') end";
        std::ofstream(root / "empty.object.json") << R"({"components":[]})";
        std::ofstream(root / "asset/level/test.level.json") << R"json({
            "character_name":"Loop",
            "triggers":[{"id":"bell","target":"Once","center":{"y":11.5}}],
            "objects":[
                {"name":"Loop","definition":"empty.object.json","instanced_components":[
                    {"$typeName":"AudioSourceComponent","$context":{
                        "clip":"tone.wav","loop":true,"volume":0.5,"spatial":true}},
                    {"$typeName":"TransformComponent","$context":{"transform":{"position":{"y":1}}}},
                    {"$typeName":"WorldLayerComponent","$context":{"alternate":false}},
                    {"$typeName":"MotorComponent","$context":{"motor_res":{"jump_height":1}}},
                    {"$typeName":"LuaComponent","$context":{"lua_script":
                        "set_float(GameObject, 'MotorComponent.m_motor_res.m_jump_height', 10)"}}
                ]},
                {"name":"Once","definition":"empty.object.json","instanced_components":[
                    {"$typeName":"AudioSourceComponent","$context":{"clip":"tone.wav"}},
                    {"$typeName":"WorldLayerComponent","$context":{"alternate":true}},
                    {"$typeName":"TransformComponent","$context":{"transform":{"position":{"y":12}}}},
                    {"$typeName":"LuaComponent","$context":{"script_file":"play.lua"}}
                ]},
                {"name":"Manual","definition":"empty.object.json","instanced_components":[
                    {"$typeName":"AudioSourceComponent","$context":{"clip":"tone.wav","play_on_start":false}}
                ]}
            ]
        })json";
    }

    float mixTone(AudioSystem& audio)
    {
        // Render two periods of the fixture. Skip the first to allow gain smoothing to settle.
        constexpr std::uint32_t frames = 4800;
        std::array<float, frames * 2> samples {};
        check(audio.mix(samples.data(), frames), "Offline audio mix failed");
        float sum = 0.f;
        for (std::size_t i = samples.size() / 2; i < samples.size(); ++i)
            sum += std::abs(samples[i]);
        return sum / frames;
    }

    void checkPlayback(Level& level, AudioSystem& audio)
    {
        const auto& ids = level.getObjectIDs();
        check(ids.size() == 3, "Missing audio objects");
        const auto loop   = level.getGObjectByID(ids[0]).lock();
        const auto once   = level.getGObjectByID(ids[1]).lock();
        const auto manual = level.getGObjectByID(ids[2]).lock();
        check(loop && once && manual, "Missing audio entities");
        auto* source = loop->tryGetComponent(AudioSourceComponent);
        auto* pose   = loop->tryGetComponent(TransformComponent);
        auto* cue    = once->tryGetComponent(AudioSourceComponent);
        auto* effect = manual->tryGetComponent(AudioSourceComponent);
        check(source && pose && cue && effect, "Missing reflected audio components");
        check(!source->play() && !audio.isInitialized(), "Editor preview opened the audio backend");

        constexpr auto jump = "MotorComponent.m_motor_res.m_jump_height";
        LuaComponent::set<float>(loop, jump, 2.f); // An unsaved edit, not the value on disk.
        g_is_editor_mode = false;
        level.tick(0.f);
        check(LuaComponent::get<float>(loop, jump) == 10.f, "Play did not apply the scripted jump height");
        LuaComponent::set<float>(loop, jump, 5.f);
        LuaComponent::set<bool>(manual, "AudioSourceComponent.m_loop", true);
        check(source->isPlaying() && !cue->isPlaying() && !effect->isPlaying() && audio.soundCount() == 1,
              "Layer or play_on_start was ignored");
        audio.setListener(Vector3::ZERO, Vector3::UNIT_Y);
        const float reference = mixTone(audio);
        check(reference > 0.001f && source->isPlaying(), "Loop did not produce audio past the end of the clip");
        source->setVolume(0.125f);
        const float quiet = mixTone(audio);
        check(quiet > reference * 0.2f && quiet < reference * 0.3f, "Live volume change did not reach the mixer");
        pose->setPosition({0, 12, 0});
        level.tick(0.f);
        const float distant = mixTone(audio);
        check(distant > 0.f && distant < quiet * 0.2f, "Spatial sound did not follow its transform");

        LuaComponent::invoke(loop, "AudioSourceComponent.stop");
        level.tick(0.f);
        check(!source->isPlaying() && !audio.soundCount(), "Stopped loop restarted on the next tick");
        check(source->play() && source->play() && audio.soundCount() == 1, "Replay leaked a voice");

        level.setAlternateLayer(true);
        level.tick(0.f);
        check(!source->isPlaying() && !source->play() && cue->isPlaying() && audio.soundCount() == 1,
              "Layer switch left a hidden source playing");
        mixTone(audio);
        audio.tick();
        level.tick(0.f);
        level.tick(0.f);
        check(!cue->isPlaying() && !audio.soundCount(), "A one-shot restarted or leaked after natural completion");

        LuaComponent::invoke(manual, "AudioSourceComponent.play");
        check(effect->isPlaying() && audio.soundCount() == 1, "Reflected playback failed for a 2D source");
        check(level.deleteGObjectByID(manual->getID()) && !audio.soundCount(),
              "Destroying an entity retained its voice");
        level.setAlternateLayer(false);
        level.tick(0.f);
        check(source->isPlaying(), "Reactivating a layer did not restore its loop");

        // Disable automatic playback: only the interaction can start the sound this time.
        LuaComponent::set<bool>(once, "AudioSourceComponent.m_play_on_start", false);
        level.setAlternateLayer(true);
        auto& input = *g_runtime_global_context.m_input_system;
        input.onKey(GLFW_KEY_E, 0, GLFW_PRESS, 0);
        level.tick(0.f);
        input.onKey(GLFW_KEY_E, 0, GLFW_RELEASE, 0);
        check(level.getInteractionEvents().size() == 1 && level.getInteractionEvents().front().id == "bell" &&
                  cue->isPlaying() && !source->isPlaying() && audio.soundCount() == 1,
              "Missing interaction audio on the activation frame");
        g_is_editor_mode = true;
        level.tick(0.f);
        check(!source->isPlaying() && !audio.soundCount(), "Leaving play retained an audio voice");
        check(LuaComponent::get<float>(loop, jump) == 2.f &&
                  LuaComponent::get<bool>(once, "AudioSourceComponent.m_play_on_start") && level.save(),
              "Play did not restore the edited float and bool before saving");
        Json result;
        check(g_runtime_global_context.m_asset_manager->loadJson(level.getLevelResUrl(), result) &&
                  result["objects"][0]["instanced_components"][3]["$context"]["motor_res"]["jump_height"].number_value() == 2,
              "Save persisted a scripted override instead of the editor value");
        g_is_editor_mode = false;
        level.tick(0.f);
        check(source->isPlaying() && std::abs(mixTone(audio) - reference) < reference * 0.05f,
              "Starting play again did not restore the authored gain and position");
    }
} // namespace

int main()
{
    const auto root = fs::temp_directory_path() /
                      ("piccolo-source-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    check(fs::create_directory(root), "Cannot create audio fixture");
    writeFixture(root);

    Reflection::TypeMetaRegister::metaRegister();
    g_is_editor_mode              = true;
    g_editor_tick_component_types = {"TransformComponent"};
    auto& ctx                     = g_runtime_global_context;
    ctx.m_logger_system           = std::make_shared<LogSystem>();
    ctx.m_config_manager          = std::make_shared<ConfigManager>();
    ctx.m_config_manager->initialize(root / "test.ini");
    ctx.m_asset_manager   = std::make_shared<AssetManager>();
    ctx.m_input_system    = std::make_shared<InputSystem>();
    ctx.m_physics_manager = std::make_shared<PhysicsManager>();
    ctx.m_physics_manager->initialize();
    ctx.m_audio_system  = std::make_shared<AudioSystem>(AudioSystem::Output::Offline);
    ctx.m_world_manager = std::make_shared<WorldManager>();
    auto& world         = *ctx.m_world_manager;
    auto& audio         = *ctx.m_audio_system;
    world.initialize();
    world.tick(0.f);
    check(world.saveCurrentLevel(), "Cannot save audio components");
    Json saved;
    const auto current = world.getCurrentActiveLevel().lock();
    const auto url = current->getLevelResUrl();
    check(ctx.m_asset_manager->loadJson(url, saved), "Cannot read saved audio fixture");
    const auto project = root / "project";
    fs::create_directories((project / url).parent_path());
    std::ofstream(project / url) << "{}";
    auto object = current->getGObjectByID(current->getObjectIDs().front());
    auto* sourceComponent = object.lock()->tryGetComponent(AudioSourceComponent);
    const auto field = Reflection::TypeMeta::newMetaFromName("AudioSourceComponent").getFieldByName("m_volume");
    for (float volume : {-0.1f, 1.2f})
    {
        LuaComponent::set<float>(object, "AudioSourceComponent.m_volume", volume);
        check(LuaComponent::get<float>(object, "AudioSourceComponent.m_volume") == .5f,
              "A script bypassed the shared volume constraint");
        // A native writer can bypass script/editor admission. Saving must still protect both copies.
        field.set(sourceComponent, &volume);
        Json runtime, source;
        check(!world.saveCurrentLevel() && !world.saveCurrentLevel(project.string()) &&
                  current->getSaveError().find("Loop") != std::string::npos &&
                  ctx.m_asset_manager->loadJson(url, runtime) && runtime == saved &&
                  ctx.m_asset_manager->loadJson((project / url).string(), source) && source == Json::object {},
              "Invalid volume overwrote the runtime or project level");
        sourceComponent->setVolume(.5f);
    }
    const auto& loop = saved["objects"][0]["instanced_components"][0]["$context"];
    check(loop["clip"].string_value() == "tone.wav" && loop["loop"].bool_value() && loop["spatial"].bool_value() &&
              loop["volume"].number_value() == 0.5 && loop["play_on_start"].bool_value(),
          "Saved level lost authored audio fields");
    check(world.reloadCurrentLevel(), "Cannot reload audio components");
    auto level = world.getCurrentActiveLevel().lock();
    check(level != nullptr, "Missing active audio level");
    checkPlayback(*level, audio);
    check(world.reloadCurrentLevel() && !audio.soundCount(), "Level replacement retained the old loop");
    world.tick(0.f);
    check(audio.soundCount() == 1, "Replacement level did not start its own loop");
    world.clear();
    check(!audio.soundCount(), "World unload retained a voice");

    level.reset();
    ctx.shutdownSystems();
    Reflection::TypeMetaRegister::metaUnregister();
    fs::remove_all(root);
}
