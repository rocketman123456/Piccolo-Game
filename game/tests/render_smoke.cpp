#include "game_ui.h"
#include "runtime/function/character/character.h"
#include "runtime/function/input/input_system.h"
#include "runtime/function/framework/component/motor/motor_component.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/render/render_camera.h"
#include "runtime/function/story/story_asset.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace Piccolo;

int main(int argc, char** argv)
{
    const bool periods = argc == 3 && std::string(argv[2]) == "--market-times";
    const bool kitayama = argc == 3 && std::string(argv[2]) == "--kitayama";
    if (argc != 2 && !periods && !kitayama && !(argc == 3 && std::string(argv[2]) == "--market"))
        return 1;
    PiccoloEngine engine;
    Narusaka::GameUI ui;
    engine.startEngine(argv[1], true);
    auto& ctx = g_runtime_global_context;
    auto* window = ctx.m_window_system->getWindow();
    int width, height;
    glfwGetFramebufferSize(window, &width, &height);
    ctx.m_render_system->updateEngineContentViewport(0, 0, width, height);
    // Drive the same cursor callback as GLFW, without mixing desktop movement or
    // focus warps into the scripted straight-line walk. ImGui installs its own callbacks next.
    const auto cursor = glfwSetCursorPosCallback(window, nullptr);
    if (!cursor)
        throw std::runtime_error("Missing game cursor callback");
    const auto key = glfwSetKeyCallback(window, nullptr);
    glfwSetKeyCallback(window, key);
    ui.initialize({ctx.m_window_system, ctx.m_render_system});
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    ui.game.attach(engine);
    const auto upperRoom = [&] {
        Json story, map;
        std::string error;
        const auto level=ctx.m_world_manager->getCurrentActiveLevel().lock();
        if (!loadStoryAsset(level->getStoryUrl(),story,error)) throw std::runtime_error(error);
        if (!ctx.m_asset_manager->loadJson(story["minimap"].string_value(),map)) throw std::runtime_error("Missing map");
        const auto& buildings=map["buildings"].array_items();
        auto tower=std::max_element(buildings.begin(),buildings.end(),[](const Json& a,const Json& b) {
            return a["floors"].int_value()<b["floors"].int_value();
        });
        if (tower==buildings.end() || (*tower)["floors"].int_value()<2) throw std::runtime_error("No upper room");
        const auto& b=*tower;
        const auto xy=[](const Json& p) { return Vector3(float(p[0].number_value()),float(p[1].number_value()),0); };
        const auto back=xy(b["front"])+xy(b["inward"])*float(b["stair_end"].number_value()+.8);
        return back+xy(b["right"])*float(b["stair_x"].number_value())+
               Vector3::UNIT_Z*float((b["floors"].int_value()-1)*b["storey"].number_value());
    };
    if (kitayama)
    {
        ctx.m_window_system->setFocusMode(true);
        engine.initialize();
        auto frames = [&](const char* expected) {
            for (int i = 0; i < 6; ++i)
                if (!engine.tickOneFrame(1.f/60.f)) throw std::runtime_error("Kitayama frame failed");
            auto level = ctx.m_world_manager->getCurrentActiveLevel().lock();
            if (!level || level->getLevelResUrl() != expected || level->getCurrentActiveCharacter().expired())
                throw std::runtime_error(std::string("Expected playable level: ") + expected);
        };
        auto cross = [&](Vector3 p) {
            auto level = ctx.m_world_manager->getCurrentActiveLevel().lock();
            auto player = level->getCurrentActiveCharacter().lock();
            auto object = player->getObject().lock();
            player->setPosition(p);
            object->tryGetComponent(TransformComponent)->setPosition(p);
            object->tryGetComponent(MotorComponent)->resetMotion(p);
            ctx.m_input_system->onKey(GLFW_KEY_E, 0, GLFW_PRESS, 0);
            ctx.m_input_system->onKey(GLFW_KEY_E, 0, GLFW_RELEASE, 0);
        };
        auto press = [&](int code) {
            key(window,code,0,GLFW_PRESS,0);
            key(window,code,0,GLFW_RELEASE,0);
            for (int i=0; i<2; ++i)
                if (!engine.tickOneFrame(1.f/60.f)) throw std::runtime_error("Kitayama preview failed");
        };
        frames("asset/level/kitayama.level.json");
        cross({-1.85f,-6,0});
        press(GLFW_KEY_T);
        if (!ui.game.talking()) throw std::runtime_error("Animal dialogue did not open");
        press(GLFW_KEY_ENTER);
        if (ui.game.talking()) throw std::runtime_error("Animal dialogue did not close");
        press(GLFW_KEY_M);
        press(GLFW_KEY_M);
        for (int i=0; i<8; ++i) press(GLFW_KEY_RIGHT_BRACKET);
        press(GLFW_KEY_RIGHT_BRACKET);
        press(GLFW_KEY_LEFT_BRACKET);
        press(GLFW_KEY_F4);
        press(GLFW_KEY_LEFT_BRACKET);
        press(GLFW_KEY_N);
        cross({-2.45f,3,0});
        frames("asset/level/kitayama.level.json");
        cross({12,9,0});
        frames("asset/level/kitayama_inner.level.json");
        const auto inner = ctx.m_world_manager->gameState();
        if (!inner || !inner->hasClue("kitayama.roster") || inner->dateTime() != "1996-04-06 15:36")
            throw std::runtime_error("Lost progress or changed the clock during lighting preview");
        press(GLFW_KEY_M);
        press(GLFW_KEY_RIGHT_BRACKET);
        cross({-8,-12,0});
        frames("asset/level/kitayama.level.json");
        cross({-1.85f,-6,0});
        press(GLFW_KEY_T);
        auto returned = ctx.m_world_manager->gameState();
        if (!returned || !ui.game.talking() || returned->dialogueSource() != StoryRuntime::Interaction::Special)
            throw std::runtime_error("Missing cross-map dialogue");
        press(GLFW_KEY_ENTER);
        if (returned->flags().at("roster_echo").bool_value() || returned->signal("script","kitayama.return"))
            throw std::runtime_error("Return event repeated");
        for (int i=0;i<3;++i) press(GLFW_KEY_N);
        press(GLFW_KEY_M);
        press(GLFW_KEY_M);
        cross({-7.2f,4.1f,0});
        frames("asset/level/kitayama.level.json");
        press(GLFW_KEY_N);
        cross({6.6f,5.45f,0});
        frames("asset/level/kitayama.level.json");
        for (int i=0;i<3;++i) press(GLFW_KEY_N);
        g_is_editor_mode = true;
        auto camera = ctx.m_render_system->getRenderCamera();
        camera->setCurrentCameraType(RenderCameraType::Editor);
        camera->lookAt({-7,-32,30},{0,-4,0},Vector3::UNIT_Z);
        frames("asset/level/kitayama.level.json");
        camera.reset();
        if (ctx.m_world_manager->gameState()) throw std::runtime_error("State exposed outside play");
        g_is_editor_mode = false;
        frames("asset/level/kitayama.level.json");
        auto fresh = ctx.m_world_manager->gameState();
        if (!fresh || fresh->hasClue("kitayama.roster")) throw std::runtime_error("Stale playtest progress");
        fresh->inspect("kitayama.roster");
        if (!ctx.m_world_manager->reloadCurrentLevel()) throw std::runtime_error("Reload failed");
        frames("asset/level/kitayama.level.json");
        if (!ctx.m_world_manager->gameState()->hasClue("kitayama.roster")) throw std::runtime_error("Reload lost progress");
        engine.clear();
        engine.shutdownEngine();
        return 0;
    }
    if (periods)
    {
        engine.initialize();
        // No focus or mouse capture: the story, crowd and camera stay at the entry pose.
        auto frame = [&] {
            if (!engine.tickOneFrame(1.f/60.f) || glfwGetWindowAttrib(window, GLFW_VISIBLE) ||
                glfwGetWindowAttrib(window, GLFW_FOCUSED))
                throw std::runtime_error("Market comparison requires a hidden, unfocused surface");
        };
        auto select = [&](int code) {
            key(window, code, 0, GLFW_PRESS, 0);
            key(window, code, 0, GLFW_RELEASE, 0);
            frame();
            frame();
            return ctx.m_render_system->pointLightStats().visible;
        };
        for (int i=0; i<4; ++i) frame();
        const auto original = ctx.m_render_system->pointLightStats().visible;
        for (int i=0; i<8; ++i)
        {
            const auto lights = select(GLFW_KEY_RIGHT_BRACKET);
            const auto stats = ctx.m_render_system->pointLightStats();
            if (i == 6 && (!stats.requested || stats.allocated != stats.requested))
                throw std::runtime_error("Visible night market lanterns missing shadow maps");
            if ((lights > 0) != (i == 0 || i >= 5))
                throw std::runtime_error("Wrong stall lighting at period " + std::to_string(i));
        }
        if (!select(GLFW_KEY_RIGHT_BRACKET) || !select(GLFW_KEY_LEFT_BRACKET) ||
            select(GLFW_KEY_F4) != original)
            throw std::runtime_error("Market preview did not wrap or restore the story light");
        engine.clear();
        engine.shutdownEngine();
        return 0;
    }
    if (argc == 3)
    {
        ctx.m_window_system->setFocusMode(true);
        engine.initialize();
        for (int frame = 0; frame < 48; ++frame)
        {
            if (frame == 14) ui.game.queueAction(Narusaka::StreetDemo::Action::Talk);
            if (frame == 16 && !ui.game.talking()) throw std::runtime_error("Market conversation unavailable");
            if (frame == 18) ui.game.queueAction(Narusaka::StreetDemo::Action::Talk);
            if (frame == 22)
            {
                g_is_editor_mode = true;
                auto camera = ctx.m_render_system->getRenderCamera();
                camera->setCurrentCameraType(RenderCameraType::Editor);
                camera->lookAt({-6,-14,33},{17,0,0},Vector3::UNIT_Z);
            }
            if (frame == 32 || frame == 37)
            {
                const float side = frame == 32 ? 1.f : -1.f;
                ctx.m_render_system->getRenderCamera()->lookAt({17+side*8,0,3.2f}, {17+side*22,0,4.2f}, Vector3::UNIT_Z);
            }
            if (frame == 42)
                ctx.m_render_system->getRenderCamera()->lookAt({39.53f,24.52f,1.62f},{37.4f,27.65f,1.22f},Vector3::UNIT_Z);
            if (frame == 45)
            {
                const auto landing=upperRoom();
                ctx.m_render_system->getRenderCamera()->lookAt(landing+Vector3(0,0,1.6f),landing+Vector3(-2,5,0),Vector3::UNIT_Z);
            }
            if (!engine.tickOneFrame(1.f/60.f) || glfwGetWindowAttrib(window, GLFW_VISIBLE) ||
                glfwGetWindowAttrib(window, GLFW_FOCUSED)) throw std::runtime_error("Hidden market frame failed");
        }
        engine.clear();
        engine.shutdownEngine();
        return 0;
    }
    const bool night = std::filesystem::path(argv[1]).filename() == "NarusakaNight.ini";
    if (!night)
        ui.game.showDebugPanel();
    ctx.m_window_system->setFocusMode(true);
    auto& input = *ctx.m_input_system;
    cursor(window, 250.5, 112.75);
    if (input.m_cursor_delta_x != 0 || input.m_cursor_delta_y != 0)
        throw std::runtime_error("Capturing the cursor rotated the camera");
    cursor(window, 249.25, 112.5);
    cursor(window, 248.5, 111.25);
    if (input.m_cursor_delta_x != 2.0 || input.m_cursor_delta_y != 1.5)
        throw std::runtime_error("Cursor events lost motion within a frame");
    ctx.m_window_system->setFocusMode(false);
    ctx.m_window_system->setFocusMode(true);
    if (input.m_cursor_delta_x != 0 || input.m_cursor_delta_y != 0)
        throw std::runtime_error("Recapturing the cursor retained stale motion");
    cursor(window, 640, 360);
    engine.initialize();

    int frames = 0;
    float max_lateral_drift = 0.f;
    for (; frames < 220; ++frames)
    {
        if (night && (frames == 20 || frames == 30))
        {
            auto level = ctx.m_world_manager->getCurrentActiveLevel().lock();
            if (!level)
                break;
            level->setAlternateLayer(frames == 20);
        }
        if (frames == 5)
            ctx.m_input_system->onKey(GLFW_KEY_W, 0, GLFW_PRESS, 0);
        if (frames == 66)
        {
            ctx.m_input_system->onKey(GLFW_KEY_W, 0, GLFW_RELEASE, 0);
            ui.game.queueAction(Narusaka::StreetDemo::Action::Talk);
        }
        if (frames == 88)
        {
            if (!ui.game.talking())
                break;
            ui.game.queueAction(Narusaka::StreetDemo::Action::First);
        }
        if (frames == 90)
        {
            // Measure steering on clear pavement, not against a randomly wandering resident.
            auto player = ctx.m_world_manager->getCurrentActiveLevel().lock()->getCurrentActiveCharacter().lock();
            const Vector3 start(30, 0, 0);
            auto object = player->getObject().lock();
            player->setPosition(start);
            object->tryGetComponent(TransformComponent)->setPosition(start);
            object->tryGetComponent(MotorComponent)->resetMotion(start);
            for (int key : {GLFW_KEY_W, GLFW_KEY_LEFT_SHIFT})
                ctx.m_input_system->onKey(key, 0, GLFW_PRESS, 0);
        }
        if (!engine.tickOneFrame(1.f / 60.f))
            break;
        auto level = ctx.m_world_manager->getCurrentActiveLevel().lock();
        auto player = level ? level->getCurrentActiveCharacter().lock() : nullptr;
        if (!player || (frames >= 90 && ui.game.talking()) || glfwGetWindowAttrib(window, GLFW_VISIBLE) ||
            glfwGetWindowAttrib(window, GLFW_FOCUSED) ||
            (frames == 219 && player->getPosition().x < 33.f) ||
            !std::isfinite(ctx.m_render_system->getRenderCamera()->position().squaredLength()))
            break;
        // Both street levels spawn at the origin facing +X.
        const auto& position = player->getPosition();
        if (!std::isfinite(position.squaredLength()))
            break;
        max_lateral_drift = std::max(max_lateral_drift, std::abs(position.y));
        if (max_lateral_drift > 0.05f)
            break;
    }
    // Sample the upper shrine and lower market after the straight-line check.
    if (frames == 220)
    {
        for (int key : {GLFW_KEY_W, GLFW_KEY_LEFT_SHIFT})
            input.onKey(key, 0, GLFW_RELEASE, 0);
        auto player = ctx.m_world_manager->getCurrentActiveLevel().lock()->getCurrentActiveCharacter().lock();
        auto object = player->getObject().lock();
        // Commit the last buffered running rotation before moving to the new viewpoints.
        object->tryGetComponent(MotorComponent)->resetMotion(player->getPosition());
        if (!engine.tickOneFrame(1.f/60.f))
            throw std::runtime_error("Could not stop for district views");
        for (const auto& p : {Vector3(45,21,3.6f), Vector3(40,-21,-1.65f), Vector3(15,8,3.8f*3.6f/13.8f), upperRoom()})
        {
            auto facing = Quaternion(Radian(p.y>0 ? 3.141593f : 1.570796f), Vector3::UNIT_Z);
            player->setRotation(facing);
            player->setPosition(p);
            object->tryGetComponent(TransformComponent)->setRotation(facing);
            object->tryGetComponent(TransformComponent)->setPosition(p);
            object->tryGetComponent(MotorComponent)->resetMotion(p);
            for (int i=0; i<12; ++i)
                if (!engine.tickOneFrame(1.f/60.f) || std::abs(player->getPosition().z-p.z)>.02f)
                    throw std::runtime_error("Lost elevated preview pose");
        }
    }
    engine.clear();
    engine.shutdownEngine();
    std::cout << "Rendered " << frames << " street frames, max lateral drift " << max_lateral_drift << " m\n";
    return frames == 220 ? 0 : 2;
}
