#include "runtime/function/audio/audio_system.h"
#include "runtime/function/navigation/navigation_grid.h"
#include "street_demo.h"
#include "test_world.h"
#include <array>
#include <iostream>
#include <map>

using namespace Piccolo;
using Demo   = Narusaka::StreetDemo;
using Action = Demo::Action;

static void check(bool ok, const std::string& reason)
{
    if (!ok)
        throw std::runtime_error(reason);
}

int main(int argc, char** argv)
{
    if (argc != 2)
        return 1;
    Narusaka::Tests::TestWorld world(argv[1]);
    auto&                       level = *world.level;
    world.ctx.m_audio_system          = std::make_shared<AudioSystem>(AudioSystem::Output::Offline);
    level.tick(.016f);
    const auto settings = Narusaka::StreetSettings::fromLevel(level);
    CharacterController  walker(Capsule {});
    NavigationGrid       grid {{-6, -3, 0}, 61, 16, .4f};
    auto                 clear = [&](Vector3 a, Vector3 b) { return walker.canTraverse(*world.scene, a, b); };
    Vector3              start {-1, -2.95f, 0}, goal {4, -2.95f, 0};
    check(!clear(start, goal), "Expected piano in the way");
    std::vector<Vector3> path;
    grid.findPath(start, goal, clear, path);
    check(path.size() > 1 && path.back() == goal, "No detour around piano");
    for (auto p : path)
    {
        check(clear(start, p), "Invalid shortcut through piano");
        start = p;
    }
    start = {-1, -2.95f, 0};
    grid.findPath(start, goal, [](auto, auto) { return false; }, path);
    check(path.empty(), "Reused a route through a newly sealed area");
    grid.findPath(start, goal, clear, path);
    check(path.size() > 1 && path.back() == goal, "Failed to replan after reopening");

    std::map<std::string, TransformComponent*> poses;
    const std::array residents {"Nao", "Gen", "Aki", "Mio", "Ren"};
    for (auto& record : level.getAllGObjects())
        poses[record.second->getName()] = record.second->tryGetComponent(TransformComponent);
    for (auto name : residents)
        check(poses[name], "Missing resident");
    const bool night = poses.count("NightWindows") != 0;
    check(level.getTimeOfDay() == (night ? "night" : "day") && settings.can_switch_layer == night &&
              !level.getStoryUrl().empty(), "Wrong street settings");
    auto position = [&](std::string name) { return poses.at(name)->getPosition(); };
    auto visit    = [&](Vector3 p) {
        poses.at("Ritsu")->setPosition(p);
        world.player->setPosition(p);
        world.player->setRotation(Quaternion(0,0,0,1));
        level.tick(.016f);
    };
    const auto naoSpawn = position("Nao");
    const auto approach = naoSpawn - Vector3::UNIT_Y;
    auto checkBody = [&](uint32_t id, Vector3 foot) {
        std::vector<AxisAlignedBox> bounds;
        world.scene->getShapeBoundingBoxes(id, bounds);
        check(bounds.size() == 1 && (bounds.front().getCenter() - foot - Vector3::UNIT_Z).length() < .001f &&
                  (bounds.front().getHalfExtent() - Vector3(.3f, .3f, 1.f)).length() < .001f,
              "Resident capsule does not match its actor");
    };
    auto naoBody = [&] {
        std::vector<PhysicsHitInfo> hits;
        const Transform pose(position("Nao") - Vector3::UNIT_Y, Quaternion::IDENTITY, Vector3::UNIT_SCALE);
        check(world.scene->sweep(walker.collisionShape(), pose.getMatrix(), Vector3::UNIT_Y, 1.f, hits,
                                 PhysicsScene::SweepFilter::WorldAndResidents) && hits.size() == 1,
              "Missing or duplicate Nao collider");
        return hits.front().body_id;
    };
    {
        Demo demo(level, settings.story_url, 1996);
        const auto body = naoBody();
        checkBody(body, naoSpawn);
        const InteractionView view {approach, Vector3::UNIT_Y, world.scene.get()};
        check(view.canReach(naoSpawn, body), "Resident blocked their own conversation");
        check(!view.canReach(naoSpawn + Vector3::UNIT_Y), "Reached through a bystander");
        check(view.faces(approach + Vector3(1,1,0)) && !view.faces(approach + Vector3(1,.99f,0)),
              "Incorrect interaction cone boundary");
        {
            Demo preview(level, settings.story_url, 1996);
            check(naoBody() == body, "Concurrent sessions replaced the same actor's body");
        }
        const auto stopped = walker.move(approach, Vector3::UNIT_Y * 20.f);
        check((stopped - (naoSpawn - Vector3::UNIT_Y * .602f)).length() < .01f, "Fast sweep passed through Nao");
        auto slow = approach;
        for (int i = 0; i < 25; ++i) slow = walker.move(slow, Vector3::UNIT_Y * .04f);
        check((slow - stopped).length() < .01f, "Walking pushed through Nao");
        const auto slide = walker.move(stopped, {.3f,.15f,0});
        check(slide.x > stopped.x + .25f && (slide - naoSpawn).length() >= .599f, "Cannot slide along Nao");
        const auto escape = walker.move(naoSpawn - Vector3::UNIT_Y * .5f, -Vector3::UNIT_Y * .5f);
        check((escape - approach).length() < .001f, "Initial resident overlap trapped player");
        check(clear(approach, naoSpawn) && clear(naoSpawn, naoSpawn), "Resident blocked world-only queries");
        std::vector<PhysicsHitInfo> hits;
        world.scene->raycast(naoSpawn + Vector3::UNIT_Z * 2.1f, -Vector3::UNIT_Z, 2.2f, hits);
        for (const auto& hit : hits)
            check(hit.body_id != body, "Resident intercepted a ground probe");
        auto restore = [&](Vector3 foot) {
            poses.at("Nao")->setPosition(foot);
            poses.at("Nao")->tick(0.f);
            demo.resetAfterLoad(level);
            checkBody(body, foot);
        };
        restore(naoSpawn + Vector3::UNIT_X * 2.f);
        check((walker.move(approach, Vector3::UNIT_Y) - naoSpawn).length() < .001f, "Load left stale resident collision");
        restore(naoSpawn);
    }
    check((walker.move(approach, Vector3::UNIT_Y) - naoSpawn).length() < .001f, "Playtest left a ghost collider");
    for (bool witness : {false, true})
    {
        Demo story(level, settings.story_url, 1996);
        const auto body = naoBody();
        auto act   = [&](Action a) { story.tick(level, 0, a); };
        visit(approach);
        world.player->setRotation(Quaternion::IDENTITY);
        act(Action::Talk);
        check(!story.talking() && story.nearby() != "Nao", "Talk reached a resident behind the player");
        auto piano = [&] {
            visit({.85f, -2.15f, 0});
            world.player->setRotation(Quaternion::IDENTITY);
            world.ctx.m_input_system->onKey(GLFW_KEY_E, 0, GLFW_PRESS, 0);
            level.tick(.016f);
            world.ctx.m_input_system->onKey(GLFW_KEY_E, 0, GLFW_RELEASE, 0);
            act(Action::None);
        };
        auto talk = [&](std::string name) {
            visit(position(name) + Vector3(0, -.85f, 0));
            act(Action::Talk);
            check(story.talking() && story.nearby() == name, "Failed to talk to " + name);
        };
        piano();
        check(story.state() == "start", "Bypassed story");
        for (auto name : {"Mio", "Ren"})
        {
            talk(name);
            act(Action::Talk);
            check(!story.talking() && story.state() == "start", "Side street conversation changed the quest");
        }
        talk("Nao");
        act(Action::Second);
        check(story.state() == "later", "Decline branch");
        talk("Nao");
        act(Action::First);
        check(story.state() == "accepted", "Accept branch");
        piano();
        check(story.state() == "heard", "Piano event missed");
        talk("Nao");
        act(witness ? Action::Second : Action::First);
        if (witness)
        {
            talk("Aki");
            act(Action::Talk);
            talk("Nao");
            act(Action::Talk);
        }
        if (witness)
        {
            check(story.story().timeline().active(), "Missing handover scene");
            for (int i = 0; i < 7; ++i) story.tick(level, .1f, Action::None);
            checkBody(body, position("Nao"));
            act(Action::Skip);
            check(std::abs(position("Nao").x-3.6f)<.001f, "Skip lost actor blocking");
            checkBody(body, position("Nao"));
        }
        check(story.state() == (witness ? "echo" : "alone") && !story.talking(), "Wrong ending");
        const auto& progress = story.story();
        check(progress.quests().at("piano").string_value() == "completed" && progress.hasClue("counter") &&
              progress.hasClue(witness ? "echo" : "alone"), "Lost quest completion or branch clue");
        check(witness ? progress.items().at("tape").int_value() == 1 &&
                        progress.quests().at("testimony").string_value() == "completed" : progress.items().empty(),
              "Incorrect evidence or reward");
        talk("Nao");
        act(Action::Talk);
        check(!witness || progress.items().at("tape").int_value()==1, "Repeated ending duplicated item");
        check(story.story().advance(10) && progress.hasClue("chime"), "Daily bell did not update journal");
    }
    {
        Demo appointment(level, settings.story_url, 1996);
        auto& story = appointment.story();
        visit(position("Gen") - Vector3::UNIT_Y * .85f);
        auto talk = [&] { appointment.tick(level, 0, Action::Talk); };
        talk();
        check(story.dialogue()["text"] == story.routine("Gen")["dialogue"]["text"] && story.speaker()=="Gen",
              "Street did not use scheduled dialogue");
        talk();
        check(story.advance(10) && story.state()=="start" && story.hasClue("chime"), "Clock forced encounter");
        talk();
        check(story.dialogue()["next"]=="extra_note" && !story.hasClue("note"), "Missing optional five o'clock lead");
        talk();
        check(story.state()=="extra_note" && story.hasClue("note"), "Optional encounter did not grant lead");
        talk();
        check(story.dialogue()["next"].is_null(), "Repeated one-time encounter");
        talk();
        visit(approach);
        talk();
        appointment.tick(level, 0, Action::First);
        check(story.state()=="accepted", "Optional encounter blocked the main quest");
        Demo missed(level, settings.story_url, 1996);
        check(missed.story().advance(15) && missed.story().talk("Gen") &&
              missed.story().dialogue()["next"].is_null() && missed.story().choose(-1) &&
              !missed.story().hasClue("note"), "Five-minute encounter leaked past 17:05");
    }
    visit({0, 0, 0});
    if (!night)
    {
        Demo life(level,settings.story_url,1996);
        auto draft=life.story().definition().object_items();
        auto cast=draft["residents"].object_items();
        for (auto& [id,person]:cast)
        {
            auto fields=person.object_items();
            fields["speed"]=0;
            fields["routine"]=Json::array{};
            person=fields;
        }
        auto testRoute=[&](const char* actor,const char* dest,Vector3 goal,const char* sequence){
            auto person=cast[actor].object_items();
            person["routine"]=Json::array {Json::object {{"id","trip"},{"behavior","sequence"},{"sequence",sequence},
                {"start","00:00"},{"end","00:00"},{"location",dest},{"speed",1.9}}};
            auto test=cast;test[actor]=person;draft["residents"]=test;
            std::string error;
            if (!life.reload(level,draft,error)) throw std::runtime_error(error);
            bool arrived=false;
            for (int i=0;i<650 && !arrived;++i)
            {
                const auto before=position(actor);
                life.tick(level,.1f,Action::None);
                level.tick(.1f);
                world.ctx.m_render_system->getSwapContext().getLogicSwapData().m_game_object_resource_desc.reset();
                const auto at=position(actor);
                check((at-before).length()<.23f && clear(at,at),"NPC teleported or crossed a wall");
                arrived=(at-goal).length()<.06f;
            }
            const auto at=position(actor);
            check(arrived,std::string(actor)+" unreachable "+dest+" at "+std::to_string(at.x)+","+std::to_string(at.y)+","+std::to_string(at.z));
        };
        testRoute("Nao","shop_inside",{5,6.3f,0},"errand");
        visit({5,7.5f,0});
        bool sawLine=false, resumed=false;
        for (int i=0;i<90;++i)
        {
            life.tick(level,.1f,Action::None);
            level.tick(.1f);
            auto& progress=life.story().progress("Nao");
            if (!resumed && progress.step==1 && progress.wait>0)
            {
                const auto left=progress.wait;
                std::string error;
                if (!life.reload(level,draft,error)) throw std::runtime_error(error);
                const auto& saved=life.story().progress("Nao");
                check(saved.step==1 && saved.wait==left,"Reload restarted an action");
                resumed=true;
            }
            sawLine |= life.residentLine().find("找到了")!=std::string::npos;
        }
        check(resumed,"Did not start the gesture");
        check(sawLine,"Nearby player missed the sequence line");
        check(life.story().progress("Nao").step==3,"Did not advance from speech to waiting");
        visit({0,0,0});
        testRoute("Nao","nao_home",naoSpawn,"return");
        testRoute("Mio","north_turn",{15,0,0},"visit");
        testRoute("Mio","mio_home",{30,21,3.6f},"return");
        testRoute("Mio","shrine",{45,28,3.6f},"return");
        testRoute("Mio","diner",{45,-6.3f,0},"return");
        testRoute("Mio","wharf_end",{63,-36,-1.65f},"return");
        testRoute("Mio","orchard",{65,21,3.6f},"return");
        testRoute("Mio","fish_shop",{95,-6.3f,0},"return");
        testRoute("Mio","lighthouse",{85,-21,-1.65f},"return");
        testRoute("Mio","mio_home",{30,21,3.6f},"return");
        testRoute("Ren","south_turn",{35,0,0},"return");
        testRoute("Ren","ren_home",{48,-21,-1.65f},"return");
    }
    Demo                         crowd(level, settings.story_url, 1996);
    const auto walkingBody = naoBody();
    std::map<std::string, float> travel;
    for (int frame = 0; frame < 500; ++frame)
    {
        crowd.tick(level, .1f, Action::None);
        std::map<std::string, Vector3> before;
        for (auto name : residents)
            before[name] = position(name);
        level.tick(.1f);
        world.ctx.m_render_system->getSwapContext().getLogicSwapData().m_game_object_resource_desc.reset();
        if (frame % 50 == 0) checkBody(walkingBody, position("Nao"));
        std::vector<Vector3> others {world.player->getPosition()};
        for (auto [name, p] : before)
        {
            auto q = position(name);
            check(clear(p, q) && (q - p).length() < .2f, name + " clipped obstacle or teleported");
            if (name == "Mio" || name == "Ren")
                check(std::abs(q.y) > 18.f && std::abs(q.y) < 26.f &&
                          std::abs(q.z - (name == "Mio" ? 3.6f : -1.65f)) < .001f,
                      name + " left the supported deck");
            for (auto point : others)
                check((q - point).length() > .73f, name + " overlapped another agent");
            others.push_back(q);
            travel[name] += (q - p).length();
        }
    }
    for (auto [name, distance] : travel)
    {
        std::cout << name << " walked " << distance << " m\n";
        check(distance > 10.f, name + " stopped wandering");
    }
    const auto stationary = position("Gen");
    check(crowd.story().advance(2) && crowd.story().routine("Gen")["behavior"]=="stay", "No shift change at five");
    for (int i=0; i<50; ++i)
    {
        crowd.tick(level,.1f,Action::None);
        level.tick(.1f);
    }
    check(position("Gen")==stationary, "Hold order retained a stale route");
    check(crowd.story().routine("Nao")["behavior"]=="goto" && crowd.story().routine("Ren")["behavior"]=="home",
          "Missing destination and home shifts");
    for (int i=0;i<100;++i)
    {
        crowd.tick(level,.1f,Action::None);
        level.tick(.1f);
    }
    check((position("Ren")-Vector3(48,-21,-1.65f)).length()<.02f, "Home shift missed original spawn");
    check((position("Nao")-Vector3(3.8f,1.9f,0)).length()<.02f, "Scheduled destination not reached");
    g_is_editor_mode = true;
    level.tick(.016f);
    check((position("Nao") - Vector3(2.9f, 1.1f, 0)).length() < .001f, "Editor spawn lost");

    // Old editor saves lack both metadata fields. Copy under an unrelated name before loading.
    Json source;
    check(world.ctx.m_asset_manager->loadJson(level.getLevelResUrl(), source), "Cannot read street");
    auto legacy = source.object_items();
    legacy.erase("story_url");
    legacy.erase("time_of_day");
    const auto root = std::filesystem::current_path() / "resident-save-test";
    std::filesystem::create_directories(root);
    const auto file = root / (night ? "legacy-b.level.json" : "legacy-a.level.json");
    check(AssetManager::writeJson(file, Json(std::move(legacy)).dump()), "Cannot write old street");
    const bool loaded = world.ctx.m_world_manager->switchLevel(file.string());
    std::filesystem::remove(file);
    check(loaded, "Cannot load old street");
    const auto copy = world.ctx.m_world_manager->getCurrentActiveLevel().lock();
    const auto restored = Narusaka::StreetSettings::fromLevel(*copy);
    check(restored.can_switch_layer == night && restored.story_url == settings.story_url,
          "Renaming a legacy street lost story or layer switching");
}
