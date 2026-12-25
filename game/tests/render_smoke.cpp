#include "game_ui.h"
#include "runtime/function/character/character.h"
#include "runtime/function/input/input_system.h"
#include "runtime/function/framework/component/motor/motor_component.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/render/render_camera.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace Piccolo;

int main(int argc, char** argv)
{
    const bool periods = argc == 3 && std::string(argv[2]) == "--market-times";
    if (argc != 2 && !periods && !(argc == 3 && std::string(argv[2]) == "--market"))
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
            if (!engine.tickOneFrame(1.f/60.f)) throw std::runtime_error("Market frame failed");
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
        if (!player || (frames >= 90 && ui.game.talking()) || (frames > 8 && !glfwGetWindowAttrib(window, GLFW_VISIBLE)) ||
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
        for (const auto& p : {Vector3(45,21,3.6f), Vector3(40,-21,-1.65f), Vector3(15,8,3.8f*3.6f/13.8f)})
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
