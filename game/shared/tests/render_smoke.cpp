#include "start_screen.h"
#include "management_feature.h"
#include <imgui_internal.h>
#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/function/framework/component/camera/camera_component.h"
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
    const bool mystery = argc == 3 && std::string(argv[2]) == "--mystery";
    if (!mystery) Narusaka::registerManagementFeature();
    const bool periods = argc == 3 && std::string(argv[2]) == "--market-times";
    const bool controls = argc == 3 && std::string(argv[2]) == "--controls";
    const bool kitayama = controls || (argc == 3 && std::string(argv[2]) == "--kitayama");
    if (argc != 2 && !mystery && !periods && !kitayama && !(argc == 3 && std::string(argv[2]) == "--market"))
        return 1;
    PiccoloEngine engine;
    Narusaka::PlayerUI ui;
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
    if (!Narusaka::Controls::loadBindings(ctx.m_asset_manager->getFullPath("asset")))
        throw std::runtime_error("Published input bindings unavailable");
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    // Keep physical controllers from overwriting scripted input during GLFW's NewFrame.
    auto& io=ImGui::GetIO();
    if (!(io.ConfigFlags & ImGuiConfigFlags_NavEnableGamepad)) throw std::runtime_error("Gamepad disabled at title");
    io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableGamepad;
    io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
    ImGuiContextHook isolate;
    isolate.Type=ImGuiContextHookType_EndFramePost;
    isolate.Callback=[](ImGuiContext* ctx,ImGuiContextHook*) {
        ctx->IO.ConfigFlags&=~ImGuiConfigFlags_NavEnableGamepad;
    };
    ImGui::AddContextHook(ImGui::GetCurrentContext(),&isolate);
    if (kitayama)
    {
        using namespace Narusaka;
        if (controls)
        {
            int connected=0;
            for (int i=GLFW_JOYSTICK_1;i<=GLFW_JOYSTICK_LAST;++i) connected+=glfwJoystickIsGamepad(i);
            std::cout << "GLFW gamepads connected: " << connected << std::endl;
        }
        if (Text::setLocale("../missing") || Text::get("title.start")!="开始游戏" ||
            !Text::setLocale("en-US") || Text::locale()!="en" || Text::get("title.start")!="Start game" ||
            Text::get("title.brand")!="N A R U S A K A     /     1 9 9 6" ||
            Text::get("play.keys")!="WASD Move   Mouse Look   E Interact" ||
            Text::get("world.talk",{{"name","[E] {name}"}})!="[E] Talk to [E] {name}" ||
            Controls::hints("{unknown} [42]")!="{unknown} [42]" || Text::lookup("missing","缺失翻译")!="缺失翻译")
            throw std::runtime_error("Locale fallback or interpolation failed");
        for (auto k : {ImGuiKey_GamepadFaceDown,ImGuiKey_GamepadStart})
        {
            ui.title="title.kitayama";
            io.AddKeyEvent(k,true);
            ctx.m_render_system->tick(1.f/60.f);
            if (ui.title || !Narusaka::Controls::usingPad()) throw std::runtime_error("Gamepad could not start game");
            const auto hint=Text::get("title.keys");
            if (hint!="Start / A  Start     /     B  Quit" && hint!="Options / Cross  Start     /     Circle  Quit")
                throw std::runtime_error("Wrong gamepad legend: "+hint);
            io.AddKeyEvent(k,false);
        }
    }
    Narusaka::Text::setLocale("zh-CN");
    ui.game.attach(engine);
    io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableGamepad;
    if (mystery)
    {
        ctx.m_window_system->setFocusMode(true);
        engine.initialize();
        auto frame=[&] {
            if (!engine.tickOneFrame(1.f/60.f)) throw std::runtime_error("Mystery frame failed");
        };
        auto press=[&](int code) {
            key(window,code,0,GLFW_PRESS,0);
            key(window,code,0,GLFW_RELEASE,0);
            frame();frame();
        };
        frame();frame();
        auto level=ctx.m_world_manager->getCurrentActiveLevel().lock();
        if (!level || level->getStoryUrl()!="asset/scripts/april.json" || !ctx.m_world_manager->gameState())
            throw std::runtime_error("Missing April session");
        for (int k:{GLFW_KEY_J,GLFW_KEY_M,GLFW_KEY_H,GLFW_KEY_B}) press(k);
        if (ui.game.ownsEscape()) throw std::runtime_error("Mystery inherited a shortcut or management feature");
        std::vector<Narusaka::ActionResult> events;
        ui.game.onAction([&](const auto& result){events.push_back(result);});
        for (int k:{GLFW_KEY_Q,GLFW_KEY_E,GLFW_KEY_DOWN,GLFW_KEY_DOWN,GLFW_KEY_ENTER}) press(k);
        if (events.empty() || events.back().action!=Narusaka::Controls::Action::Journal ||
            events.back().phase!=Narusaka::ActionPhase::Completed || !ui.game.ownsEscape() || ui.game.farmMenu())
            throw std::runtime_error("April journal unavailable");
        press(GLFW_KEY_ESCAPE);
        if (ui.game.ownsEscape() || !ctx.m_window_system->getFocusMode()) throw std::runtime_error("April journal kept focus");
        for (int k:{GLFW_KEY_Q,GLFW_KEY_E,GLFW_KEY_E}) press(k);
        if (events.back().action!=Narusaka::Controls::Action::Map || !ui.game.ownsEscape())
            throw std::runtime_error("April map unavailable");
        press(GLFW_KEY_ESCAPE);
        if (ui.game.ownsEscape()) throw std::runtime_error("April map kept focus");
        level.reset();
        engine.clear();engine.shutdownEngine();
        return 0;
    }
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
            ctx.m_world_manager->getCurrentActiveLevel().lock()->interactions().selectTarget({});
            ctx.m_input_system->requestInteraction();
        };
        auto press = [&](int code) {
            key(window,code,0,GLFW_PRESS,0);
            key(window,code,0,GLFW_RELEASE,0);
            for (int i=0; i<2; ++i)
                if (!engine.tickOneFrame(1.f/60.f)) throw std::runtime_error("Kitayama preview failed");
        };
        frames("asset/level/kitayama.level.json");
        if (controls)
        {
            auto tap=[&](ImGuiKey button) {
                io.AddKeyEvent(button,true);frames("asset/level/kitayama.level.json");
                io.AddKeyEvent(button,false);frames("asset/level/kitayama.level.json");
            };
            auto checkMove=[&](bool moving,bool sprint) {
                const auto command=ctx.m_input_system->getGameCommand();
                if (bool(command & unsigned(GameCommand::forward))!=moving ||
                    bool(command & unsigned(GameCommand::sprint))!=sprint)
                    throw std::runtime_error("Unexpected gamepad walk/run state");
            };
            io.AddKeyAnalogEvent(ImGuiKey_GamepadLStickUp,true,1.f);
            frames("asset/level/kitayama.level.json");
            checkMove(true,false);
            tap(ImGuiKey_GamepadL3);
            checkMove(true,true);
            io.AddKeyAnalogEvent(ImGuiKey_GamepadLStickUp,false,0.f);
            frames("asset/level/kitayama.level.json");
            checkMove(false,false);
            movePlayer({-14,7,0},true);
            io.AddKeyAnalogEvent(ImGuiKey_GamepadLStickUp,true,1.f);
            frames("asset/level/kitayama.level.json");
            checkMove(true,true);
            tap(ImGuiKey_GamepadL3);
            checkMove(true,false);
            io.AddKeyAnalogEvent(ImGuiKey_GamepadLStickUp,false,0.f);
            frames("asset/level/kitayama.level.json");
            InputSystem probe;
            probe.setRepeat(0.f,0.f);
            std::vector<KeyPhase> phases;
            probe.registerOnKeyEvent([&](const KeyEvent& event) {
                if (event.key!=GLFW_KEY_DOWN || event.heldSeconds<0) throw std::runtime_error("Invalid navigation event");
                phases.push_back(event.phase);
            });
            probe.onKey(GLFW_KEY_DOWN,0,GLFW_PRESS,0);
            probe.onKey(GLFW_KEY_DOWN,0,GLFW_REPEAT,0);
            if (!probe.isKeyDown(GLFW_KEY_DOWN)) throw std::runtime_error("Lost navigation key");
            probe.tick();
            probe.onKey(GLFW_KEY_DOWN,0,GLFW_RELEASE,0);
            if (probe.isKeyDown(GLFW_KEY_DOWN) || phases!=std::vector<KeyPhase>{KeyPhase::Press,KeyPhase::Repeat,KeyPhase::Hold,KeyPhase::Release})
                throw std::runtime_error("Incorrect navigation event order");
            press(GLFW_KEY_H);press(GLFW_KEY_M);press(GLFW_KEY_F);
            const auto& debug=*ctx.m_render_debug_config;
            const auto original=debug.collisions;
            const bool sound=debug.sound_sources;
            press(GLFW_KEY_F7);press(GLFW_KEY_F10);
            if (debug.collisions!=original || debug.sound_sources!=sound)
                throw std::runtime_error("Engine debug keys bypassed gameplay controls");
            if (ui.game.ownsEscape() ||
                (ctx.m_input_system->getGameCommand() & unsigned(GameCommand::free_carema)))
                throw std::runtime_error("Debug keys active at startup");
            press(GLFW_KEY_F1);
            auto* help=ImGui::FindWindowByName("操作速查  /  F1###game-shortcuts");
            if (!help || !help->Active || help->DrawList->VtxBuffer.empty() || !ui.game.ownsEscape() || ctx.m_window_system->getFocusMode())
                throw std::runtime_error("Shortcut window did not render or capture input");
            press(GLFW_KEY_F2);press(GLFW_KEY_H);press(GLFW_KEY_B);
            if (!help->Active || ui.game.farmMenu()) throw std::runtime_error("Help leaked keys");
            press(GLFW_KEY_ESCAPE);
            for (int k:{GLFW_KEY_F,GLFW_KEY_F7,GLFW_KEY_F10,GLFW_KEY_H,GLFW_KEY_M,GLFW_KEY_J,GLFW_KEY_I}) press(k);
            if (debug.collisions!=original || debug.sound_sources!=sound || ui.game.ownsEscape() ||
                (ctx.m_input_system->getGameCommand() & unsigned(GameCommand::free_carema)) || !ctx.m_window_system->getFocusMode())
                throw std::runtime_error("Legacy key took control after closing help");
            tap(ImGuiKey_GamepadStart);
            if (!ui.game.ownsEscape() || ctx.m_window_system->getFocusMode()) throw std::runtime_error("Quick menu did not capture input");
            tap(ImGuiKey_GamepadDpadDown);
            tap(ImGuiKey_GamepadFaceDown);
            tap(ImGuiKey_GamepadFaceRight);
            if (!ui.game.ownsEscape()) throw std::runtime_error("Back skipped the group list");
            tap(ImGuiKey_GamepadFaceDown);
            tap(ImGuiKey_GamepadFaceDown);
            if (!ui.game.ownsEscape() || ui.game.farmMenu() || ctx.m_window_system->getFocusMode()) throw std::runtime_error("Build group lost selection");
            tap(ImGuiKey_GamepadFaceRight);
            tap(ImGuiKey_GamepadFaceRight);
            if (ui.game.ownsEscape()) throw std::runtime_error("Could not leave construction");
            tap(ImGuiKey_GamepadFaceLeft);
            if (!ui.game.farmMenu()) throw std::runtime_error("Home bag did not open");
            tap(ImGuiKey_GamepadStart);
            press(GLFW_KEY_F1);press(GLFW_KEY_ESCAPE);
            tap(ImGuiKey_GamepadFaceRight);
            if (!ui.game.farmMenu() || ctx.m_window_system->getFocusMode()) throw std::runtime_error("Back skipped inventory layer");
            tap(ImGuiKey_GamepadFaceRight);
            movePlayer({-4.8f,3.5f,0},true);
            frames("asset/level/kitayama.level.json");
            tap(ImGuiKey_GamepadFaceLeft);
            if (!ui.game.farmMenu() || ctx.m_window_system->getFocusMode()) throw std::runtime_error("Gamepad bag did not open");
            Narusaka::Text::setLocale("en");
            tap(ImGuiKey_GamepadDpadRight);tap(ImGuiKey_GamepadFaceDown);
            tap(ImGuiKey_GamepadFaceLeft);tap(ImGuiKey_GamepadR1);
            tap(ImGuiKey_GamepadFaceRight);
            if (ui.game.farmMenu() || !ctx.m_window_system->getFocusMode()) throw std::runtime_error("Gamepad failed to close storage");
            io.AddKeyEvent(ImGuiKey_W,true);frames("asset/level/kitayama.level.json");
            if (Narusaka::Text::get("farm.bag")!="B Bag") throw std::runtime_error("Keyboard switch lost locale");
            press(GLFW_KEY_F1);
            if (!help->Active || help->DrawList->VtxBuffer.empty()) throw std::runtime_error("English controls missing");
            press(GLFW_KEY_ESCAPE);
            press(GLFW_KEY_Q);
            press(GLFW_KEY_E);
            press(GLFW_KEY_DOWN);
            press(GLFW_KEY_DOWN);
            press(GLFW_KEY_ENTER);
            if (!ui.game.farmMenu()) throw std::runtime_error("Explore group did not open bag");
            press(GLFW_KEY_ESCAPE);
            press(GLFW_KEY_Q);
            io.AddKeyAnalogEvent(ImGuiKey_GamepadLStickUp,true,1.f);
            frames("asset/level/kitayama.level.json");
            checkMove(false,false);
            io.AddKeyAnalogEvent(ImGuiKey_GamepadLStickUp,false,0.f);
            press(GLFW_KEY_ESCAPE);
            if (ui.game.ownsEscape() || !ctx.m_window_system->getFocusMode()) throw std::runtime_error("Quick menu retained input");
            auto clickRow=[&](int rows,int row) {
                const auto size=io.DisplaySize;
                io.AddMousePosEvent(size.x*.5f,size.y*.5f-(106+48*rows)*.5f+75+48*row);
                frames("asset/level/kitayama.level.json");
                io.AddMouseButtonEvent(0,true); frames("asset/level/kitayama.level.json");
                io.AddMouseButtonEvent(0,false); frames("asset/level/kitayama.level.json");
            };
            io.AddMouseButtonEvent(1,true);frames("asset/level/kitayama.level.json");
            io.AddMouseButtonEvent(1,false);frames("asset/level/kitayama.level.json");
            if (!ui.game.ownsEscape()) throw std::runtime_error("Missing contextual menu");
            press(GLFW_KEY_ESCAPE);
            press(GLFW_KEY_Q);
            clickRow(1,0);clickRow(3,2);
            if (!ui.game.farmMenu()) throw std::runtime_error("Quick menu click missed bag");
            press(GLFW_KEY_ESCAPE);
            tap(ImGuiKey_GamepadStart);
            tap(ImGuiKey_GamepadFaceDown);
            tap(ImGuiKey_GamepadFaceDown);
            tap(ImGuiKey_GamepadFaceLeft);
            if (!ui.game.ownsEscape() || ui.game.farmMenu()) throw std::runtime_error("Map leaked bag action");
            tap(ImGuiKey_GamepadFaceRight);
            if (ui.game.ownsEscape()) throw std::runtime_error("Map did not close");
            movePlayer({4.5f,-13.4f,0},true);
            frames("asset/level/kitayama.level.json");
            std::vector<Narusaka::ActionResult> results;
            ui.game.onAction([&](const auto& event){results.push_back(event);});
            press(GLFW_KEY_E);
            press(GLFW_KEY_Q);
            if (results.size()!=2 || results.front().phase!=Narusaka::ActionPhase::Started ||
                results.back().check!=Narusaka::ActionCheck::Busy) throw std::runtime_error("Work accepted concurrent menu");
            press(GLFW_KEY_ESCAPE);
            if (ui.game.ownsEscape() || results.back().phase!=Narusaka::ActionPhase::Interrupted ||
                !(results.front().target==results.back().target)) throw std::runtime_error("Cancelled work retained focus or target");
            results.clear();
            tap(ImGuiKey_GamepadFaceUp);
            if (!ui.game.ownsEscape() || results.empty() || results.back().target.kind!=Narusaka::Target::Plot)
                throw std::runtime_error("More actions lost the focused plot");
            tap(ImGuiKey_GamepadFaceDown);
            if (!ui.game.ownsEscape() || results.back().action!=Narusaka::Controls::Action::Interact ||
                results.back().phase!=Narusaka::ActionPhase::Started)
                throw std::runtime_error("Context confirmation did not start farm work");
            for (int i=0;i<10;++i) frames("asset/level/kitayama.level.json");
            if (results.size()!=3 || results.back().phase!=Narusaka::ActionPhase::Completed ||
                !(results.back().target==results.front().target)) throw std::runtime_error("Farm work duplicated or lost its target");
            engine.clear();engine.shutdownEngine();
            return 0;
        }
        auto choose=[&](bool build,int row) {
            press(GLFW_KEY_Q);
            if (build) press(GLFW_KEY_DOWN);
            press(GLFW_KEY_E);
            while (row-->0) press(GLFW_KEY_DOWN);
            press(GLFW_KEY_E);
        };
        movePlayer({-14,7,0},true);
        for (int cycle=0;cycle<2;++cycle)
        {
            frames("asset/level/kitayama.level.json");
            choose(true,0);
            if (!ui.game.ownsEscape() || ctx.m_window_system->getFocusMode()) throw std::runtime_error("House controls unavailable");
            press(GLFW_KEY_1);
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
                auto* camera=level->getCurrentActiveCharacter().lock()->getObject().lock()->tryGetComponent(CameraComponent);
                auto wallY=[&](float pitch){
                    camera->setInitialPitch(Radian(pitch));
                    frames("asset/level/kitayama.level.json");
                    for (const auto& [_,o]:level->getAllGObjects())
                        if (o->getName().find("KitayamaHousePlot.plot:build_wall_")!=std::string::npos)
                            return o->tryGetComponent(TransformComponent)->getPosition().y;
                    throw std::runtime_error("Missing wall preview");
                };
                const float farY=wallY(.35f),nearY=wallY(.91f),normalY=wallY(.68f);
                if (!(nearY<normalY && normalY<farY)) throw std::runtime_error("Camera pitch did not move wall preview");
                auto resizePreview=[&](float delta,const char* type){
                    io.AddMouseWheelEvent(0,delta);
                    frames("asset/level/kitayama.level.json");
                    const auto prefix=std::string("kitayama.KitayamaHousePlot.plot:")+type+"_";
                    for (const auto& [_,o]:level->getAllGObjects())
                        if (o->getName().find(prefix)==0 && ctx.m_render_system->getObjectWorldBounds(o->getID())) return;
                    throw std::runtime_error("Missing resized preview: "+prefix);
                };
                resizePreview(1,"build_wall_2");
                auto tap=[&](ImGuiKey button){
                    io.AddKeyEvent(button,true);frames("asset/level/kitayama.level.json");
                    io.AddKeyEvent(button,false);frames("asset/level/kitayama.level.json");
                };
                auto resize=[&](std::initializer_list<ImGuiKey> keys){
                    io.AddKeyEvent(ImGuiKey_GamepadL2,true);frames("asset/level/kitayama.level.json");
                    for (auto key:keys) tap(key);
                    io.AddKeyEvent(ImGuiKey_GamepadL2,false);frames("asset/level/kitayama.level.json");
                    if (!ctx.m_window_system->getFocusMode()) throw std::runtime_error("Sizing opened the bag");
                };
                auto visible=[&](const char* name){
                    int count=0;
                    for (const auto& [_,o]:level->getAllGObjects())
                        if (o->getName().find(std::string("kitayama.KitayamaHousePlot.plot:")+name)==0 &&
                            ctx.m_render_system->getObjectWorldBounds(o->getID())) ++count;
                    return count;
                };
                resize({ImGuiKey_GamepadDpadRight,ImGuiKey_GamepadDpadRight});
                if (visible("build_wall_4_")!=1) throw std::runtime_error("Gamepad wall size");
                tap(ImGuiKey_GamepadFaceDown);tap(ImGuiKey_GamepadL2);tap(ImGuiKey_GamepadFaceDown);
                if (visible("build_window_")) throw std::runtime_error("Oversize window showed a freestanding wall");
                resize({ImGuiKey_GamepadDpadLeft,ImGuiKey_GamepadDpadLeft,ImGuiKey_GamepadDpadLeft,ImGuiKey_GamepadDpadDown});
                auto windowShift=[&](float pitch) {
                    const float pixels=ctx.m_window_system->getWindowSize()[1]/Math::degreesToRadians(ctx.m_render_system->getRenderCamera()->getFOV().y);
                    ctx.m_input_system->onCursorPos(0,(pitch-.68f)*pixels);
                    frames("asset/level/kitayama.level.json");
                    for (const auto& [_,o]:level->getAllGObjects())
                        if (o->getName().find("KitayamaHousePlot.plot:build_window_2_4_")!=std::string::npos)
                        {
                            auto* mesh=o->tryGetComponent(MeshComponent);
                            const float shift=mesh->partMatrix(0)[2][3];
                            const auto& top=mesh->partMatrix(2);
                            if (std::abs(mesh->partMatrix(1)[2][2]*.5f-.5f-shift)>.001f ||
                                std::abs(top[2][2]*1.5f+top[2][3]-1.5f-shift)>.001f ||
                                std::abs(top[2][2]*2.75f+top[2][3]-2.75f)>.001f)
                                throw std::runtime_error("Gap in pitched window wall");
                            return shift;
                        }
                    throw std::runtime_error("Missing window preview");
                };
                ctx.m_input_system->onCursorPos(0,0);
                if (windowShift(.45f)<=0 || windowShift(.91f)>=0) throw std::runtime_error("Window ignored mouse pitch");
                if (windowShift(.81f)!=0) throw std::runtime_error("Window stuck at lower limit after reversing mouse pitch");
                io.AddKeyAnalogEvent(ImGuiKey_GamepadRStickUp,true,1.f);frames("asset/level/kitayama.level.json");
                io.AddKeyAnalogEvent(ImGuiKey_GamepadRStickUp,false,0.f);
                if (windowShift(.81f)<=0) throw std::runtime_error("Window ignored right stick pitch");
                io.AddMouseButtonEvent(0,true);frames("asset/level/kitayama.level.json");
                io.AddMouseButtonEvent(0,false);frames("asset/level/kitayama.level.json");
                if (visible("build_window_2_4_")!=1 || visible("build_wall_4_")!=2) throw std::runtime_error("Window did not split wall");
                tap(ImGuiKey_GamepadL3);
                for (int i=0;i<3;++i) tap(ImGuiKey_GamepadDpadDown);
                tap(ImGuiKey_GamepadFaceDown);
                if (visible("build_window_") || visible("build_wall_4_")!=1) throw std::runtime_error("Removing window did not restore wall");
                tap(ImGuiKey_GamepadBack);
                if (!visible("build_window_2_4_")) throw std::runtime_error("Gamepad undo lost window");
                tap(ImGuiKey_GamepadR2);
                if (visible("build_window_")) throw std::runtime_error("Gamepad redo left window");
                tap(ImGuiKey_GamepadBack);tap(ImGuiKey_GamepadBack);tap(ImGuiKey_GamepadBack);
                if (visible("build_wall_") || visible("build_window_")) throw std::runtime_error("Gamepad undo left wall");
                tap(ImGuiKey_GamepadFaceLeft);press(GLFW_KEY_4);resizePreview(-3,"build_floor_1");
                resize({ImGuiKey_GamepadDpadUp});
                if (visible("build_floor_2_")!=1) throw std::runtime_error("Gamepad floor size");
                auto tileX=[&](){
                    for (const auto& [_,o]:level->getAllGObjects())
                        if (o->getName().find("KitayamaHousePlot.plot:build_floor_2_")!=std::string::npos)
                            return o->tryGetComponent(TransformComponent)->getPosition().x;
                    throw std::runtime_error("Direction resized floor without L2");
                };
                const float x=tileX();tap(ImGuiKey_GamepadDpadRight);
                if (std::abs(tileX()-x-Narusaka::Room::cell)>.001f) throw std::runtime_error("L2 release did not restore positioning");
                tap(ImGuiKey_GamepadL2);
                if (ctx.m_window_system->getFocusMode()) throw std::runtime_error("Tap L2 did not open furniture");
                tap(ImGuiKey_GamepadFaceLeft);tap(ImGuiKey_GamepadFaceDown);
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
                tap(ImGuiKey_GamepadR3);
                if (!slabs(1)) throw std::runtime_error("Shrine landing did not select upper grid");
                press(GLFW_KEY_ESCAPE);
                at(-18,-18);at(-23,-20);
                if (!ui.game.ownsEscape()) throw std::runtime_error("Left design at plot edge");
                press(GLFW_KEY_ESCAPE);
                press(GLFW_KEY_DOWN);press(GLFW_KEY_E);
                if (ui.game.ownsEscape()) throw std::runtime_error("Plot draft did not close");
                at(-23,-23);at(-14,-14);
                choose(true,0);
                bool restored=false;
                for (const auto& [_,o]:level->getAllGObjects())
                    if (o->getName().find(":build_stairs_")!=std::string::npos && slabs(1)) restored=true;
                if (!restored) throw std::runtime_error("Missing cached shrine draft");
            }
            press(GLFW_KEY_ESCAPE);
            if (ui.game.ownsEscape()) press(GLFW_KEY_ESCAPE);
            if (ui.game.ownsEscape()) {press(GLFW_KEY_DOWN);press(GLFW_KEY_E);}
            if (ui.game.ownsEscape()) throw std::runtime_error("House controls stuck");
            ui.game.previewHour(cycle==0?std::optional<float>(23.5f):std::nullopt);
        }
        cross({-1.85f,-6,0});
        frames("asset/level/kitayama.level.json");
        press(GLFW_KEY_E);
        if (!ui.game.talking()) throw std::runtime_error("Animal dialogue did not open");
        press(GLFW_KEY_E);
        if (ui.game.talking()) throw std::runtime_error("Animal dialogue did not close");
        choose(false,0);
        press(GLFW_KEY_ESCAPE);
        ui.game.previewHour(23.5f);
        choose(false,1);
        cross({-2.45f,2.5f,0});
        frames("asset/level/kitayama.level.json");
        choose(false,0);
        if (!ui.game.ownsEscape()) throw std::runtime_error("Map did not open");
        cross({12,8.5f,0});
        frames("asset/level/kitayama.level.json");
        press(GLFW_KEY_ESCAPE);
        cross({12,8.5f,0});
        frames("asset/level/kitayama_inner.level.json");
        const auto inner = ctx.m_world_manager->gameState();
        if (!inner || !inner->hasClue("kitayama.roster") || inner->dateTime() != "1996-04-06 15:36")
            throw std::runtime_error("Lost progress or changed the clock during lighting preview");
        press(GLFW_KEY_Q);
        if (ui.game.ownsEscape()) throw std::runtime_error("Empty quick menu in unmapped scene");
        ui.game.previewHour(6.25f);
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
        for (int i=0;i<3;++i) choose(false,1);
        choose(false,0);
        press(GLFW_KEY_ESCAPE);
        cross({-7.2f,3.6f,0});
        frames("asset/level/kitayama.level.json");
        choose(false,1);
        cross({6.6f,4.95f,0});
        frames("asset/level/kitayama.level.json");
        for (int i=0;i<3;++i) choose(false,1);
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
            if (key==GLFW_KEY_UNKNOWN)
            {
                io.AddKeyEvent(ImGuiKey_GamepadR2,true);advance(1);
                io.AddKeyEvent(ImGuiKey_GamepadR2,false);advance(1);
            }
            else press(key);
            advance(3);
            if (!objectNamed("Ritsu")->tryGetComponent(AnimationComponent)->paused() ||
                objectNamed("KitayamaHeldTool")->tryGetComponent(MeshComponent)->isVisible()!=prop)
                throw std::runtime_error("Missing farm pose or wrong hand prop: "+std::to_string(slot));
            advance(5);
        };
        cross({4.5f,-13.4f,0});
        advance(2);
        work(5,true);
        work(5,false,GLFW_KEY_UNKNOWN);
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
        auto tap=[&](ImGuiKey button) {
            io.AddKeyEvent(button,true);advance(1);
            io.AddKeyEvent(button,false);advance(1);
        };
        auto selectedCell=[&] {
            const auto* draw=ImGui::GetDrawData();
            float left=io.DisplaySize.x,right=0;
            for (auto* list:draw->CmdLists) for (const auto& v:list->VtxBuffer)
                if (v.col==IM_COL32(105,77,38,255))
                {
                    left=std::min(left,v.pos.x);
                    right=std::max(right,v.pos.x);
                }
            return right-left;
        };
        const float beltWidth=selectedCell();
        tap(ImGuiKey_GamepadFaceLeft);
        if (!ui.game.farmMenu() || ctx.m_window_system->getFocusMode()) throw std::runtime_error("Bag did not open");
        if (std::abs(beltWidth-74*Narusaka::Controls::inventoryZoom*Narusaka::Controls::inventoryScale(io.DisplaySize.x,io.DisplaySize.y))>2 ||
            std::abs(selectedCell()-beltWidth)>1)
            throw std::runtime_error("Quick belt/backpack slot width mismatch: "+std::to_string(beltWidth)+" / "+std::to_string(selectedCell()));
        tap(ImGuiKey_GamepadDpadRight);tap(ImGuiKey_GamepadFaceDown);
        tap(ImGuiKey_GamepadFaceLeft);tap(ImGuiKey_GamepadR1);
        tap(ImGuiKey_GamepadFaceRight);
        if (ui.game.farmMenu() || !ctx.m_window_system->getFocusMode()) throw std::runtime_error("Gamepad failed to close storage");
        choose(false,2);
        const float scale=std::min({1.f,io.DisplaySize.x/960.f,io.DisplaySize.y/620.f})*.85f;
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
        tap(ImGuiKey_GamepadFaceLeft);
        advance(3);
        const auto source=point(280,72),stored=point(-280,-212);
        drag(source,stored);
        if (count("turnip")) throw std::runtime_error("Stored goods counted as carried");
        drag(stored,source);
        if (count("turnip")!=1) throw std::runtime_error("Withdrawal lost crop");
        tap(ImGuiKey_GamepadFaceLeft);
        press(GLFW_KEY_ESCAPE);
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
        press(GLFW_KEY_ESCAPE);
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
        work(6,false,GLFW_KEY_UNKNOWN);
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
        constexpr float hours[]={6.25f,9.5f,12.25f,14.5f,16.f+50.f/60.f,18.25f,20.f,23.5f};
        auto select = [&](std::optional<float> hour) {
            ui.game.previewHour(hour);
            frame();
            frame();
            return ctx.m_render_system->pointLightStats().visible;
        };
        for (int i=0; i<4; ++i) frame();
        const auto original = ctx.m_render_system->pointLightStats().visible;
        for (int i=0; i<8; ++i)
        {
            const auto lights = select(hours[i]);
            const auto stats = ctx.m_render_system->pointLightStats();
            if (i == 6 && (!stats.requested || stats.allocated != stats.requested))
                throw std::runtime_error("Visible night market lanterns missing shadow maps");
            if ((lights > 0) != (i == 0 || i >= 5))
                throw std::runtime_error("Wrong stall lighting at period " + std::to_string(i));
        }
        if (!select(hours[0]) || !select(hours[7]) ||
            select(std::nullopt) != original)
            throw std::runtime_error("Market preview did not restore the story light");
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
        advance(4);
        const auto facing=player->getRotation()*Vector3::NEGATIVE_UNIT_Y;
        auto sticks=[&](bool down) {
            for (auto k : {ImGuiKey_GamepadLStickUp,ImGuiKey_GamepadRStickRight})
                io.AddKeyAnalogEvent(k,down,down?1.f:0.f);
        };
        sticks(true);advance(10);
        if ((player->getPosition()-foot).length()<.05f || (facing-player->getRotation()*Vector3::NEGATIVE_UNIT_Y).length()<.01f)
            throw std::runtime_error("Gamepad did not move and turn during exploration");
        sticks(false);advance(3);
        if (input.getGameCommand() & unsigned(GameCommand::forward)) throw std::runtime_error("Gamepad movement stuck");
        using namespace Narusaka::Controls;
        const auto interact=hints("[E] 交谈");
        if (interact!="[A] 交谈" && interact!="[叉] 交谈") throw std::runtime_error("Lost pad hints on release");
        io.AddKeyEvent(ImGuiKey_W,true);advance(1);
        io.AddKeyEvent(ImGuiKey_W,false);advance(1);
        io.AddKeyAnalogEvent(ImGuiKey_GamepadLStickUp,true,.15f);advance(1);
        if (usingPad() || hints("[E] {Esc}")!="[E] Esc") throw std::runtime_error("Drift replaced keyboard hints");
        io.AddKeyAnalogEvent(ImGuiKey_GamepadLStickUp,true,.8f);advance(1);
        if (hints("[E] 交谈")!=interact) throw std::runtime_error("Stick did not restore pad hints");
        io.AddMouseWheelEvent(0,1);advance(1);
        io.AddKeyAnalogEvent(ImGuiKey_GamepadLStickUp,true,.78f);advance(1);
        sticks(false);advance(2);
        if (usingPad()) throw std::runtime_error("Held stick replaced mouse hints");
        sticks(true);advance(2);
        io.BackendFlags&=~ImGuiBackendFlags_HasGamepad;advance(2);
        if (usingPad() || (input.getGameCommand() & unsigned(GameCommand::forward)))
            throw std::runtime_error("Disconnected pad retained movement or hints");
        io.BackendFlags|=ImGuiBackendFlags_HasGamepad;
        sticks(false);advance(1);
        player->setRotation(inward);player->setPosition(foot);
        object->tryGetComponent(TransformComponent)->setRotation(inward);
        object->tryGetComponent(TransformComponent)->setPosition(foot);
        object->tryGetComponent(MotorComponent)->resetMotion(foot);
        advance(4);
        auto pad=[&](ImGuiKey k){
            io.AddKeyEvent(k,true);advance(1);
            io.AddKeyEvent(k,false);advance(1);
        };
        pad(ImGuiKey_GamepadStart);pad(ImGuiKey_GamepadDpadDown);pad(ImGuiKey_GamepadFaceDown);
        pad(ImGuiKey_GamepadDpadUp);pad(ImGuiKey_GamepadFaceDown);advance(1);
        if (!ui.game.ownsEscape() || ctx.m_window_system->getFocusMode()) throw std::runtime_error("Construction panel missing");
        const auto panelFacing=player->getRotation()*Vector3::NEGATIVE_UNIT_Y;
        sticks(true);advance(5);sticks(false);advance(2);
        if ((player->getPosition()-foot).length()>.01f || (panelFacing-player->getRotation()*Vector3::NEGATIVE_UNIT_Y).length()>.01f)
            throw std::runtime_error("Gamepad moved player behind panel");
        pad(ImGuiKey_GamepadFaceRight);
        if (ui.game.ownsEscape() || !ctx.m_window_system->getFocusMode()) throw std::runtime_error("Construction did not release input");
        press(GLFW_KEY_Q);press(GLFW_KEY_DOWN);press(GLFW_KEY_E);press(GLFW_KEY_DOWN);press(GLFW_KEY_E);
        if (!ui.game.ownsEscape() || ctx.m_window_system->getFocusMode()) throw std::runtime_error("Furniture bag did not release pointer");
        press(GLFW_KEY_2);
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
        key(window,GLFW_KEY_W,0,GLFW_PRESS,0);pad(ImGuiKey_GamepadFaceUp);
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
        advance(5);pad(ImGuiKey_GamepadStart);pad(ImGuiKey_GamepadDpadDown);
        pad(ImGuiKey_GamepadFaceDown);pad(ImGuiKey_GamepadFaceDown);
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
        pad(ImGuiKey_GamepadR3);pad(ImGuiKey_GamepadL1);pad(ImGuiKey_GamepadR1);advance(3);
        bool deck=false;
        for (const auto& [_,o]:level->getAllGObjects())
            if (o->getName().find(lot->id+":auto_floor_")==0 && ctx.m_render_system->getObjectWorldBounds(o->getID())) deck=true;
        if (!deck || std::abs(player->getPosition().z-position.z-lot->height)>.2f) throw std::runtime_error("No usable second floor: deck="+std::to_string(deck)+" height="+std::to_string(player->getPosition().z-position.z));
        pad(ImGuiKey_GamepadL1);advance(3);
        if (std::abs(player->getPosition().z-position.z)>.2f) throw std::runtime_error("Cannot return downstairs");
        pad(ImGuiKey_GamepadFaceRight);pad(ImGuiKey_GamepadStart);advance(3);
        if (ui.game.ownsEscape()) throw std::runtime_error("Gamepad could not save construction");
    }
    engine.clear();
    engine.shutdownEngine();
    std::cout << "Rendered " << frames << " street frames, max lateral drift " << max_lateral_drift << " m\n";
    return frames == 220 ? 0 : 2;
}
