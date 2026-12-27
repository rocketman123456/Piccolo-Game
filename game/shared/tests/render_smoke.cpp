#include "game_ui.h"
#include <imgui_internal.h>
#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/function/framework/component/mesh/mesh_component.h"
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
        auto movePlayer = [&](Vector3 p, bool north) {
            auto level = ctx.m_world_manager->getCurrentActiveLevel().lock();
            auto player = level->getCurrentActiveCharacter().lock();
            auto object = player->getObject().lock();
            player->setRotation(north ? Quaternion(0,0,0,1) : Quaternion::IDENTITY);
            player->setPosition(p);
            object->tryGetComponent(TransformComponent)->setPosition(p);
            object->tryGetComponent(MotorComponent)->resetMotion(p);
        };
        auto cross = [&](Vector3 p, bool north = true) {
            movePlayer(p,north);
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
        movePlayer({-14,7,0},true);
        for (int cycle=0;cycle<2;++cycle)
        {
            frames("asset/level/kitayama.level.json");
            press(GLFW_KEY_H);
            if (!ui.game.ownsEscape() || ctx.m_window_system->getFocusMode()) throw std::runtime_error("House controls unavailable");
            press(GLFW_KEY_I);press(GLFW_KEY_H);press(GLFW_KEY_1);
            if (!ctx.m_window_system->getFocusMode()) throw std::runtime_error("Plot preview captured the camera");
            if (!cycle)
            {
                const auto level=ctx.m_world_manager->getCurrentActiveLevel().lock();
                auto at=[&](float x,float expected) {
                    movePlayer({x,7,0},true);
                    frames("asset/level/kitayama.level.json");
                    if (std::abs(level->getCurrentActiveCharacter().lock()->getPosition().x-expected)>.05f)
                        throw std::runtime_error("Wrong construction perimeter");
                };
                auto slabs=[&](int floor) {
                    int count=0;
                    for (const auto& [_,o]:level->getAllGObjects())
                        if (o->getName().find("KitayamaHousePlot.plot:auto_floor_")!=std::string::npos &&
                            std::abs(o->tryGetComponent(TransformComponent)->getPosition().z-floor*3.f)<.1f) ++count;
                    return count;
                };
                if (!slabs(0) || slabs(1)) throw std::runtime_error("Wrong shrine starting floor");
                press(GLFW_KEY_6);press(GLFW_KEY_E);press(GLFW_KEY_ESCAPE);
                if (slabs(1)) throw std::runtime_error("Shrine stairs created a deck");
                const auto player=level->getCurrentActiveCharacter().lock();
                ctx.m_input_system->onKey(GLFW_KEY_W,0,GLFW_PRESS,0);
                for (int i=0;i<300 && player->getPosition().z<2.6f;++i)
                    if (!engine.tickOneFrame(1.f/60.f)) throw std::runtime_error("Shrine stair frame failed");
                ctx.m_input_system->onKey(GLFW_KEY_W,0,GLFW_RELEASE,0);
                frames("asset/level/kitayama.level.json");
                const auto landing=player->getPosition();
                if (landing.z<2.5f || slabs(1)) throw std::runtime_error("Shrine stair landing unavailable: "+std::to_string(landing.x)+", "+std::to_string(landing.y)+", "+std::to_string(landing.z));
                press(GLFW_KEY_P);
                if (!slabs(1)) throw std::runtime_error("Shrine landing did not select upper grid");
                press(GLFW_KEY_ESCAPE);
                at(-18,-18);at(-23,-20);
                if (!ui.game.ownsEscape()) throw std::runtime_error("Left design at plot edge");
                press(GLFW_KEY_ESCAPE);
                at(-23,-23);at(-14,-14);
                press(GLFW_KEY_H);
                bool restored=false;
                for (const auto& [_,o]:level->getAllGObjects())
                    if (o->getName().find(":build_stairs_")!=std::string::npos && slabs(1)) restored=true;
                if (!restored) throw std::runtime_error("Missing cached shrine draft");
            }
            press(GLFW_KEY_ESCAPE);
            if (ui.game.ownsEscape()) press(GLFW_KEY_ESCAPE);
            if (ui.game.ownsEscape()) throw std::runtime_error("House controls stuck");
            press(cycle==0 ? GLFW_KEY_LEFT_BRACKET : GLFW_KEY_F4);
        }
        cross({-1.85f,-6,0});
        frames("asset/level/kitayama.level.json");
        press(GLFW_KEY_E);
        if (!ui.game.talking()) throw std::runtime_error("Animal dialogue did not open");
        press(GLFW_KEY_E);
        if (ui.game.talking()) throw std::runtime_error("Animal dialogue did not close");
        press(GLFW_KEY_M);
        press(GLFW_KEY_M);
        for (int i=0; i<8; ++i) press(GLFW_KEY_RIGHT_BRACKET);
        press(GLFW_KEY_RIGHT_BRACKET);
        press(GLFW_KEY_LEFT_BRACKET);
        press(GLFW_KEY_F4);
        press(GLFW_KEY_LEFT_BRACKET);
        press(GLFW_KEY_N);
        cross({-2.45f,2.5f,0});
        frames("asset/level/kitayama.level.json");
        cross({12,8.5f,0});
        frames("asset/level/kitayama_inner.level.json");
        const auto inner = ctx.m_world_manager->gameState();
        if (!inner || !inner->hasClue("kitayama.roster") || inner->dateTime() != "1996-04-06 15:36")
            throw std::runtime_error("Lost progress or changed the clock during lighting preview");
        press(GLFW_KEY_M);
        press(GLFW_KEY_RIGHT_BRACKET);
        cross({-8,-12.5f,0});
        frames("asset/level/kitayama.level.json");
        cross({-1.85f,-6,0});
        frames("asset/level/kitayama.level.json");
        press(GLFW_KEY_E);
        auto returned = ctx.m_world_manager->gameState();
        if (!returned || !ui.game.talking() || returned->dialogueSource() != StoryRuntime::Interaction::Special)
            throw std::runtime_error("Missing cross-map dialogue");
        press(GLFW_KEY_ENTER);
        if (returned->flags().at("roster_echo").bool_value() || returned->signal("script","kitayama.return"))
            throw std::runtime_error("Return event repeated");
        for (int i=0;i<3;++i) press(GLFW_KEY_N);
        press(GLFW_KEY_M);
        press(GLFW_KEY_M);
        cross({-7.2f,3.6f,0});
        frames("asset/level/kitayama.level.json");
        press(GLFW_KEY_N);
        cross({6.6f,4.95f,0});
        frames("asset/level/kitayama.level.json");
        for (int i=0;i<3;++i) press(GLFW_KEY_N);
        g_is_editor_mode = true;
        auto camera = ctx.m_render_system->getRenderCamera();
        camera->setCurrentCameraType(RenderCameraType::Editor);
        camera->lookAt({-7,-32,30},{0,-4,0},Vector3::UNIT_Z);
        frames("asset/level/kitayama.level.json");
        camera->setCurrentCameraType(RenderCameraType::Motor);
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
        auto advance=[&](int n) {
            while (n--) if (!engine.tickOneFrame(.1f)) throw std::runtime_error("Farm frame failed");
        };
        const auto objectNamed=[&](const std::string& name) {
            for (auto& [_,obj]:ctx.m_world_manager->getCurrentActiveLevel().lock()->getAllGObjects())
                if (obj->getName()==name) return obj;
            throw std::runtime_error("Missing object: "+name);
        };
        const auto count=[&](const char* id) {
            const auto& items=ctx.m_world_manager->gameState()->items();
            return items.count(id)?items.at(id).int_value():0;
        };
        auto work=[&](int slot,bool prop,int key=GLFW_KEY_E) {
            auto* pose=objectNamed("Ritsu")->tryGetComponent(TransformComponent);
            pose->setRotation(Quaternion(0,0,0,1));
            press(GLFW_KEY_1+slot-1);
            press(key);
            advance(3);
            if (!objectNamed("Ritsu")->tryGetComponent(AnimationComponent)->paused() ||
                objectNamed("KitayamaHeldTool")->tryGetComponent(MeshComponent)->isVisible()!=prop)
                throw std::runtime_error("Missing farm pose or wrong hand prop: "+std::to_string(slot));
            advance(5);
        };
        cross({4.5f,-13.4f,0});
        advance(2);
        work(5,true);
        work(5,false);
        work(5,true);
        advance(43);
        work(5,true);
        advance(43);
        work(1,false);
        if (count("turnip")!=1 || count("turnip_seed")!=7) throw std::runtime_error("Harvest failed");
        cross({-4.8f,3.5f,0});
        advance(2);
        if (count("turnip_seed")!=8 || count("tomato_seed")!=4 || count("corn_seed")!=4 ||
            count("cabbage_seed")!=4 || count("pumpkin_seed")!=4) throw std::runtime_error("Missing seed refill");
        auto openChest=[&] {
            cross({3.6f,4.8f,0},false);
            advance(3);
            auto* lid=objectNamed("KitayamaSaleLid")->tryGetComponent(TransformComponent);
            const float opening=lid->getRotation().x;
            if (opening>=-.05f || !ctx.m_window_system->getFocusMode()) throw std::runtime_error("Skipped lid animation");
            advance(4);
            if (lid->getRotation().x>=opening || !ui.game.farmMenu() || ctx.m_window_system->getFocusMode())
                throw std::runtime_error("Sale panel did not open after lid");
        };
        auto& io=ImGui::GetIO();
        auto drag=[&](ImVec2 from,ImVec2 to,int mouse=0) {
            io.AddMousePosEvent(from.x,from.y);
            advance(1);
            io.AddMouseButtonEvent(mouse,true);
            advance(1);
            io.AddMousePosEvent(to.x,to.y);
            advance(1);
            io.AddMouseButtonEvent(mouse,false);
            advance(1);
        };
        press(GLFW_KEY_B);
        if (!ui.game.farmMenu() || ctx.m_window_system->getFocusMode()) throw std::runtime_error("Bag did not open");
        const float scale=std::min({1.f,io.DisplaySize.x/712.f,io.DisplaySize.y/520.f});
        auto point=[&](float x,float y) { return ImVec2(io.DisplaySize.x*.5f+x*scale,io.DisplaySize.y*.5f+y*scale); };
        drag(point(200,-56),point(280,-56));
        io.AddMousePosEvent(point(280,-56).x,point(280,-56).y);
        advance(1);
        io.AddMouseButtonEvent(0,true);
        advance(1);
        press(GLFW_KEY_ESCAPE);
        io.AddMouseButtonEvent(0,false);
        advance(1);
        if (!ui.game.farmMenu()) throw std::runtime_error("Escape closed bag while dragging");
        press(GLFW_KEY_C);
        advance(3);
        const float k=std::min({1.f,io.DisplaySize.x/712.f,io.DisplaySize.y/640.f});
        const ImVec2 source(io.DisplaySize.x*.5f+280*k,io.DisplaySize.y*.5f+72*k);
        const ImVec2 stored(io.DisplaySize.x*.5f-280*k,io.DisplaySize.y*.5f-212*k);
        drag(source,stored);
        if (count("turnip")) throw std::runtime_error("Stored goods counted as carried");
        drag(stored,source);
        if (count("turnip")!=1) throw std::runtime_error("Withdrawal lost crop");
        press(GLFW_KEY_C);
        press(GLFW_KEY_B);
        openChest();
        const auto crop=point(280,8),tray=point(-276,-131),button=point(250,-131);
        const int before=ctx.m_world_manager->gameState()->money();
        const auto lastCell=point(-40,-131);
        drag(crop,lastCell);
        drag(lastCell,tray);
        drag(tray,crop);
        drag(button,button);
        drag(point(-280,8),tray);
        drag(button,button);
        if (count("turnip")!=1 || count("hoe")!=1 || ctx.m_world_manager->gameState()->money()!=before)
            throw std::runtime_error("Withdrawal or tool protection failed");
        drag(crop,tray);
        press(GLFW_KEY_ESCAPE);
        advance(6);
        if (ui.game.farmMenu() || !ctx.m_window_system->getFocusMode() ||
            std::abs(objectNamed("KitayamaSaleLid")->tryGetComponent(TransformComponent)->getRotation().x)>.001f)
            throw std::runtime_error("Chest did not close");
        if (count("turnip")!=1 || ctx.m_world_manager->gameState()->money()!=before)
            throw std::runtime_error("Closing sold unconfirmed goods");
        openChest();
        drag(crop,lastCell);
        drag(button,tray);
        if (count("turnip")!=1 || ctx.m_world_manager->gameState()->money()!=before)
            throw std::runtime_error("Staging or cancelling a click sold goods");
        drag(button,button);
        drag(button,button);
        if (count("turnip")!=0 || ctx.m_world_manager->gameState()->money()!=before+36)
            throw std::runtime_error("Sale did not settle exactly once");
        if (!ctx.m_world_manager->gameState()->exchange({{"turnip",3}})) throw std::runtime_error("Missing crop grant");
        advance(2);
        drag(crop,tray,1);
        drag(button,button);
        if (count("turnip")!=2 || ctx.m_world_manager->gameState()->money()!=before+72)
            throw std::runtime_error("Right drag did not sell exactly one crop");
        press(GLFW_KEY_B);
        advance(6);
        const int balance=ctx.m_world_manager->gameState()->money();
        cross({12,8.5f,0});
        frames("asset/level/kitayama_inner.level.json");
        cross({-8,-12.5f,0});
        frames("asset/level/kitayama.level.json");
        if (ctx.m_world_manager->gameState()->money()!=balance || count("hoe")!=1)
            throw std::runtime_error("Trade lost or starter kit duplicated on return");
        cross({4.5f,-13.4f,0});
        advance(2);
        work(6,false,GLFW_KEY_R);
        if (count("carrot_seed")!=5) throw std::runtime_error("Tilled soil lost on return");
        g_is_editor_mode=true;
        advance(2);
        g_is_editor_mode=false;
        advance(2);
        if (count("carrot_seed")!=6 || ctx.m_world_manager->gameState()->money()!=0)
            throw std::runtime_error("Farm inventory leaked into next playtest");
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
            auto level = ctx.m_world_manager->getCurrentActiveLevel().lock();
            auto player = level->getCurrentActiveCharacter().lock();
            for (const auto& [id, npc] : level->getAllGObjects())
                if (npc->getName() == "Nao")
                {
                    const auto d = npc->tryGetComponent(TransformComponent)->getPosition() - player->getPosition();
                    player->setRotation(Quaternion(Radian(std::atan2(d.x,-d.y)), Vector3::UNIT_Z));
                    break;
                }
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
            const Quaternion east(Radian(std::atan2(1.f,0.f)), Vector3::UNIT_Z);
            player->setRotation(east);
            object->tryGetComponent(TransformComponent)->setRotation(east);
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
        Narusaka::RoomCatalog catalog;
        if (!catalog.load(ctx.m_asset_manager->getFullPath("asset"))) throw std::runtime_error("No room catalog");
        const auto home=std::find_if(catalog.rooms.begin(),catalog.rooms.end(),[](const auto& r){return r.scene=="street" && r.editable && !r.plot;});
        if (home==catalog.rooms.end()) throw std::runtime_error("No editable home");
        const auto at=Narusaka::worldPose(*home,{0,2,0,180});
        const Vector3 foot(at.x,at.y,at.z);
        const Quaternion inward(Radian(at.angle*.01745329252f),Vector3::UNIT_Z);
        player->setRotation(inward);player->setPosition(foot);
        object->tryGetComponent(TransformComponent)->setRotation(inward);
        object->tryGetComponent(TransformComponent)->setPosition(foot);
        object->tryGetComponent(MotorComponent)->resetMotion(foot);
        auto advance=[&](int n) {while (n--) if (!engine.tickOneFrame(1.f/60.f)) throw std::runtime_error("Decoration frame failed");};
        auto press=[&](int k) {key(window,k,0,GLFW_PRESS,0);key(window,k,0,GLFW_RELEASE,0);advance(3);};
        advance(4);press(GLFW_KEY_K);
        if (!ui.game.ownsEscape() || ctx.m_window_system->getFocusMode()) throw std::runtime_error("Construction panel missing");
        press(GLFW_KEY_ESCAPE);
        if (ui.game.ownsEscape() || !ctx.m_window_system->getFocusMode()) throw std::runtime_error("Construction did not release input");
        press(GLFW_KEY_I);
        if (!ui.game.ownsEscape() || ctx.m_window_system->getFocusMode()) throw std::runtime_error("Furniture bag did not release pointer");
        press(GLFW_KEY_1);
        auto level=ctx.m_world_manager->getCurrentActiveLevel().lock();
        auto held=[&]() -> std::shared_ptr<GObject> {
            for (const auto& [_,o] : level->getAllGObjects())
                if (o->getName().find(home->id+":")==0 && o->getName().find("_1",home->id.size()+1)!=std::string::npos &&
                    o->tryGetComponent(MeshComponent) && o->tryGetComponent(MeshComponent)->isVisible()) return o;
            return {};
        };
        auto model=held();
        if (!model || !ui.game.ownsEscape() || !ctx.m_window_system->getFocusMode()) throw std::runtime_error("Missing in-world furniture");
        const auto id=model->getID();
        const auto before=ctx.m_render_system->getObjectWorldBounds(id);
        if (!before) throw std::runtime_error("Furniture not submitted to renderer");
        const auto direction=player->getRotation()*Vector3::NEGATIVE_UNIT_Y;
        cursor(window,640,360);cursor(window,720,360);
        key(window,GLFW_KEY_W,0,GLFW_PRESS,0);press(GLFW_KEY_R);
        for (int i=0;i<90 && (player->getPosition()-foot).length()<Narusaka::Room::cell+.05f;++i) advance(1);
        key(window,GLFW_KEY_W,0,GLFW_RELEASE,0);advance(2);
        const auto after=ctx.m_render_system->getObjectWorldBounds(id);
        if ((player->getPosition()-foot).length()<.1f) throw std::runtime_error("Decoration froze movement");
        if ((direction-player->getRotation()*Vector3::NEGATIVE_UNIT_Y).length()<.01f) throw std::runtime_error("Decoration froze camera");
        if (!after || (after->getCenter()-before->getCenter()).length()<.1f)
            throw std::runtime_error("Decoration froze model: "+model->getName()+", travel="+std::to_string((player->getPosition()-foot).length()));
        press(GLFW_KEY_ESCAPE);press(GLFW_KEY_ESCAPE);
        if (ui.game.ownsEscape() || held() || ctx.m_render_system->getObjectWorldBounds(id))
            throw std::runtime_error("Decoration preview leaked");
        const auto lot=std::find_if(catalog.rooms.begin(),catalog.rooms.end(),[](const auto& r){return r.plot && r.scene=="street";});
        if (lot==catalog.rooms.end()) throw std::runtime_error("Missing construction plot");
        const auto entry=Narusaka::worldPose(*lot,{0,1,0,0});
        const Vector3 position(entry.x,entry.y,entry.z);
        player->setPosition(position);
        object->tryGetComponent(TransformComponent)->setPosition(position);
        object->tryGetComponent(MotorComponent)->resetMotion(position);
        // GLFW clears HasGamepad on machines without a controller before each NewFrame.
        ImGuiContextHook hook;
        hook.Type=ImGuiContextHookType_NewFramePre;
        hook.Callback=[](ImGuiContext* ctx,ImGuiContextHook*){ctx->IO.BackendFlags|=ImGuiBackendFlags_HasGamepad;};
        const auto padHook=ImGui::AddContextHook(ImGui::GetCurrentContext(),&hook);
        auto pad=[&](ImGuiKey k){
            ImGui::GetIO().AddKeyEvent(k,true);advance(1);
            ImGui::GetIO().AddKeyEvent(k,false);advance(1);
        };
        advance(5);pad(ImGuiKey_GamepadFaceLeft);
        if (!ui.game.ownsEscape() || ctx.m_window_system->getFocusMode()) throw std::runtime_error("House panel missing");
        pad(ImGuiKey_GamepadL1);pad(ImGuiKey_GamepadL1);pad(ImGuiKey_GamepadFaceDown);
        bool stairPreview=false;
        for (const auto& [_,o]:level->getAllGObjects())
            if (o->getName().find(lot->id+":build_stairs_")==0 && ctx.m_render_system->getObjectWorldBounds(o->getID())) stairPreview=true;
        if (!stairPreview) throw std::runtime_error("Gamepad stair category missing");
        pad(ImGuiKey_GamepadFaceLeft);pad(ImGuiKey_GamepadR1);
        pad(ImGuiKey_GamepadFaceDown);pad(ImGuiKey_GamepadFaceUp);
        if (!ctx.m_window_system->getFocusMode()) throw std::runtime_error("House preview blocked camera");
        bool wall=false;
        for (const auto& [_,o]:level->getAllGObjects())
            if (o->getName().find(lot->id+":build_wall_")==0 && ctx.m_render_system->getObjectWorldBounds(o->getID())) wall=true;
        if (!wall) throw std::runtime_error("No rendered wall preview");
        pad(ImGuiKey_GamepadR1);advance(3);
        if (std::abs(player->getPosition().z-position.z)>.2f) throw std::runtime_error("Virtual grid moved player");
        press(GLFW_KEY_P);pad(ImGuiKey_GamepadL1);pad(ImGuiKey_GamepadR1);advance(3);
        bool deck=false;
        for (const auto& [_,o]:level->getAllGObjects())
            if (o->getName().find(lot->id+":auto_floor_")==0 && ctx.m_render_system->getObjectWorldBounds(o->getID())) deck=true;
        if (!deck || std::abs(player->getPosition().z-position.z-lot->height)>.2f) throw std::runtime_error("No usable second floor");
        pad(ImGuiKey_GamepadL1);advance(3);
        ImGui::RemoveContextHook(ImGui::GetCurrentContext(),padHook);
        if (std::abs(player->getPosition().z-position.z)>.2f) throw std::runtime_error("Cannot return downstairs");
        press(GLFW_KEY_ESCAPE);press(GLFW_KEY_ESCAPE);
        if (ui.game.ownsEscape()) throw std::runtime_error("House panel did not close");
    }
    engine.clear();
    engine.shutdownEngine();
    std::cout << "Rendered " << frames << " street frames, max lateral drift " << max_lateral_drift << " m\n";
    return frames == 220 ? 0 : 2;
}
