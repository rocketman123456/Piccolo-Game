#include "test_world.h"
#include "room_runtime.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/audio/audio_system.h"
#include "runtime/function/framework/component/audio/audio_source_component.h"
#include "runtime/function/framework/component/lua/game_state.h"
#include "sol/sol.hpp"
#include "street_demo.h"
#include "farm.h"
#include "shrine_music.h"
#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/function/framework/component/motor/motor_component.h"
#include <chrono>
#include <fstream>
#include <cmath>
#include <iostream>

using namespace Piccolo;

int main(int argc, char** argv)
{
    if (argc != 2) return 1;
    Narusaka::Tests::TestWorld world(argv[1], {0,-7,0});
    auto& ctx = world.ctx;
    ctx.m_audio_system = std::make_shared<AudioSystem>(AudioSystem::Output::Offline);
    {
        sol::state lua;
        lua.open_libraries(sol::lib::base);
        bindLuaGameState(lua);
        lua.script("assert(not game.ready() and not game.emit('repair') and game.quest('q') == nil)");
        std::string error;
        auto state = std::make_shared<StoryRuntime>();
        auto data = Json::parse(R"({"initial":"s","clock":{"start":"1996-04-06 21:30"},"world":{"money":5},
            "quests":{"q":"修桥"},"items":{"wood":"木材"},"clues":{"note":"便条"},
            "states":{"s":{"effects":{"quests":{"q":"active"},"clues":["note"]}}},
            "rules":{"gather":{"trigger":"script","target":"gather","effects":{"items":{"wood":2}}},
            "repair":{"trigger":"script","target":"repair","once":"ever","when":{"items":{"wood":2}},
            "effects":{"money":-3,"items":{"wood":-2},"flags":{"repaired.bridge":true},"quests":{"q":"completed"}}},
            "ordinary":{"trigger":"inspect","target":"ordinary","effects":{"money":10}}}})",error);
        if (!error.empty() || !state->load(data,error)) throw std::runtime_error(error);
        ctx.m_world_manager->bindGameState(state);
        lua.script(R"(
            assert(game.ready() and game.quest('q') == 'active' and game.has_clue('note'))
            assert(game.date_time() == '1996-04-06 21:30' and game.hour() == 21.5 and game.is_night())
            assert(game.weather() == 'clear' and game.quest('unknown') == nil and game.item_count('unknown') == 0)
            assert(not game.emit('unknown') and not game.emit('ordinary') and not game.emit('repair'))
            assert(not game.repaired('bridge') and game.money() == 5)
            assert(game.emit('gather') and game.item_count('wood') == 2 and game.emit('repair'))
            assert(game.repaired('bridge') and game.flag('repaired.bridge') and game.item_count('wood') == 0)
            assert(game.emit('gather') and not game.emit('repair') and game.money() == 2)
        )");
        const auto saved = state->snapshot();
        if (!state->load(data,error) || !state->restore(saved,error)) throw std::runtime_error(error);
        lua.script("assert(game.quest('q') == 'completed' and game.repaired('bridge') and not game.emit('repair'))");
        state.reset();
        lua.script("assert(not game.ready() and not game.repaired('bridge'))");
    }
    {
        using Narusaka::StreetDemo;
        StreetDemo demo(*world.level,world.level->getStoryUrl(),1996);
        if (!demo.error().empty()) throw std::runtime_error(demo.error());
        auto& story = demo.story();
        const auto initial=story.snapshot();
        if (story.exchange({{"stone",-1},{"wood",2}},10) || story.exchange({{"unknown",1}}) ||
            story.exchange({{"wood",.5}}) || story.snapshot()!=initial)
            throw std::runtime_error("Rejected trade changed inventory or money");
        story.inspect("kitayama.umbrellas");
        story.inspect("kitayama.umbrellas");
        story.inspect("kitayama.roster");
        if (story.state()!="rounds") throw std::runtime_error("Duplicate observation advanced the story");
        const auto saved = story.snapshot();
        std::string error;
        if (!story.restore(saved,error)) throw std::runtime_error(error);
        story.inspect("kitayama.ledger");
        if (story.state()!="saturday") throw std::runtime_error("Unordered investigation failed");
        auto update = [&] { demo.tick(*world.level,0,StreetDemo::Action::None); };
        const auto& stops = story.definition()["navigation"].array_items();
        bool foundCat = false;
        for (size_t i=0; i<stops.size(); ++i)
        {
            update();
            if (demo.map().route().empty()) throw std::runtime_error("No path to stop "+std::to_string(i));
            if (stops[i][0]=="KitayamaCat")
            {
                foundCat = true;
                world.player->setPosition({-1.85f,-6,0});
                world.player->setRotation(Quaternion(0,0,0,1));
                update();
                if (!demo.map().arrived()) throw std::runtime_error("Missing cat arrival");
                demo.tick(*world.level,0,StreetDemo::Action::Talk);
                if (story.speaker()!="KitayamaCat" || story.dialogue()["text"].string_value().find("周六")==std::string::npos)
                    throw std::runtime_error("Missing cat dialogue after investigation");
                demo.tick(*world.level,0,StreetDemo::Action::Confirm);
                world.player->setPosition({0,-7,0});
            }
            demo.cycleDestination();
        }
        if (!foundCat) throw std::runtime_error("Missing cat destination");
        update();
        if (!demo.map().route().empty()) throw std::runtime_error("Disabled route still visible");
        demo.cycleDestination();
        world.player->setPosition({0,16,0});
        update();
        if (demo.map().remaining()<=10.5f) throw std::runtime_error("Path crosses the hall");
        world.player->setPosition({2,11,.72f});
        update();
        if (demo.map().route().size()<2) throw std::runtime_error("Missing doorway path");
        world.player->setPosition({0,5.5f,0});
        update();
        if (!demo.map().arrived()) throw std::runtime_error("Missing arrival");
        world.player->setPosition({0,-7,0});
        struct Pet { TransformComponent* pose; AnimationComponent* anim; float x; bool walk{},run{}; };
        std::map<std::string,Pet> pets;
        for (const auto& [id,obj] : world.level->getAllGObjects())
            if (auto* anim = obj->tryGetComponent(AnimationComponent); anim && obj->getName()!="Ritsu")
            {
                auto* pose = obj->tryGetComponent(TransformComponent);
                pets.emplace(obj->getName(),Pet{pose,anim,pose->getPosition().x});
            }
        CharacterController walker(Capsule{});
        const auto rabbit = pets.at("KitayamaRabbitWest").pose->getPosition();
        if ((walker.move(rabbit-Vector3::UNIT_X,Vector3::UNIT_X)-rabbit).length()<.3f)
            throw std::runtime_error("Player walked through resting rabbit");
        for (int i=0; i<65; ++i)
        {
            demo.tick(*world.level,.1f,StreetDemo::Action::None);
            world.level->tick(.1f);
            ctx.m_render_system->getSwapContext().getLogicSwapData().m_game_object_resource_desc.reset();
            for (auto& [name,p] : pets)
            {
                const float x = p.pose->getPosition().x;
                p.walk |= x>p.x && p.anim->gait()>.9f;
                p.run |= x<p.x && p.anim->gait()>1.9f;
                p.x = x;
            }
        }
        for (auto name : {"KitayamaCat","KitayamaDog","KitayamaFox"})
            if (!pets.at(name).walk || !pets.at(name).run) throw std::runtime_error(name);
        for (auto name : {"KitayamaRabbitWest","KitayamaRabbitEast"})
            if (pets.at(name).anim->gait()>.1f || !pets.at(name).anim->poseRevision()) throw std::runtime_error(name);
    }
    {
        Narusaka::StreetDemo demo(*world.level,world.level->getStoryUrl(),1996);
        auto& story=demo.story();
        int plots=0;
        for (const auto& [_,obj]:world.level->getAllGObjects())
        {
            if (obj->getName().rfind("KitayamaPlot_",0)!=0) continue;
            const auto p=obj->tryGetComponent(TransformComponent)->getPosition();
            if (std::abs(p.x)<3 || std::abs(p.x)>=23 || p.y<-20 || p.y>=4 ||
                p.x!=std::floor(p.x)+.5f || p.y!=std::floor(p.y)+.5f)
                throw std::runtime_error("Off-grid field: "+obj->getName());
            ++plots;
        }
        if (plots!=2*20*24) throw std::runtime_error("Incomplete fields");
        using Narusaka::Controls::Action;
        Narusaka::Farm farm;
        farm.bind(*world.level,story);
        auto count=[&](const char* id) {
            auto it=story.items().find(id);
            return it==story.items().end()?0:it->second.int_value();
        };
        auto wait=[&](int n) { while (n--) farm.tick(*world.level,.1f); };
        auto use=[&](int slot,bool accepted=true) {
            world.player->setRotation(Quaternion(0,0,0,1));
            farm.tick(*world.level,0);
            farm.command({Action::Local,GLFW_KEY_1+slot-1});
            farm.command({Action::UseHeld});
            wait(3);
            auto* anim=world.player->getObject().lock()->tryGetComponent(AnimationComponent);
            if (anim->paused()!=accepted || farm.busy()!=accepted)
                throw std::runtime_error("Unexpected farm action in slot "+std::to_string(slot));
            wait(6);
            if (anim->paused() || farm.busy()) throw std::runtime_error("Farm action locked locomotion");
        };
        world.player->setPosition({-14.5f,-10.4f,0});
        farm.tick(*world.level,0);
        farm.command({Action::Local,GLFW_KEY_2});
        for (int frames:{3,7})
        {
            farm.command({Action::UseHeld});
            wait(frames);
            if (!farm.busy()) throw std::runtime_error("Gesture ended before cancellation");
            farm.command({Action::Cancel});
            if (farm.busy() || count("wood")) throw std::runtime_error("Cancelled work consumed a resource");
        }
        use(1,false);
        use(2);
        use(2,false);
        world.player->setPosition({3.5f,-13.4f,0});
        use(3);
        if (count("stone")!=1 || count("wood")!=1) throw std::runtime_error("Wrong clearing yield");
        world.player->setPosition({4.5f,-13.4f,0});
        use(6,false);
        use(1);
        use(4);
        use(6);
        use(1,false);
        use(5,false);
        wait(60);
        farm.detach();
        farm.bind(*world.level,story);
        wait(90);
        use(1,false);
        use(4);
        wait(72);
        use(5);
        if (count("carrot_seed")!=5 || count("turnip_seed")!=8 || count("carrot")!=1)
            throw std::runtime_error("Dry crop grew, reseeded or lost on return");
        use(5);
        wait(60);
        use(4);
        wait(42);
        use(4);
        wait(42);
        use(5);
        if (count("turnip")!=1 || count("turnip_seed")!=7) throw std::runtime_error("Replant failed");
        farm.detach();
        namespace fs=std::filesystem;
        const auto saves=fs::temp_directory_path()/("farm-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        ctx.m_window_system=std::make_shared<WindowSystem>();
        Narusaka::Farm game(saves);
        game.bind(*world.level,story);
        auto choose=[](Narusaka::Farm& bag,int row) {
            bag.command({Action::Menu});
            if (!bag.actionsOpen() || row>=bag.actionCount()) throw std::runtime_error("Missing inventory action");
            while (row-->0) bag.command({Action::Down});
            bag.command({Action::Confirm});
        };
        game.command({Action::Inventory});
        choose(game,4);
        if (story.money()!=0 || !story.exchange({},105)) throw std::runtime_error("Invalid expansion charge");
        choose(game,4);
        choose(game,4); // After expansion this row changes to page selection.
        choose(game,7);
        if (count("apron")!=1 || count("stone") || count("wood") || story.money()!=5)
            throw std::runtime_error("Crafting or one-time expansion failed");
        choose(game,7);
        choose(game,6);
        if (count("apron") || count("soup")!=1 || count("carrot") || count("turnip"))
            throw std::runtime_error("Equipment or cooking lost ingredients");
        choose(game,6);
        game.command({Action::Cancel});
        if (count("soup")) throw std::runtime_error("Meal did not consume soup");
        game.tick(*world.level,0);
        game.command({Action::Local,GLFW_KEY_1});
        game.command({Action::UseHeld});
        for (int i=0;i<9;++i) game.tick(*world.level,.1f);
        game.command({Action::PreviousSlot});
        for (int i=0;i<5;++i) game.command({Action::NextSlot});
        game.command({Action::UseHeld});
        for (int i=0;i<9;++i) game.tick(*world.level,.1f);
        if (count("turnip_seed")!=6 || !game.save()) throw std::runtime_error("Wheel selection or save failed");
        game.detach();
        const auto file=saves/"kitayama-v2.json";
        std::ifstream input(file);
        std::string error;
        const auto saved=Json::parse(std::string(std::istreambuf_iterator<char>(input),{}),error);
        const auto& field=saved["plots"][0];
        Narusaka::Inventory catalog;
        if (!catalog.load(ctx.m_asset_manager->getFullPath("asset/items.json"),error) || !error.empty() ||
            saved["inventory"]["slots"][0]["durability"].int_value()!=catalog.defs[Narusaka::Hoe].durability-1 ||
            field["x"].int_value()!=4 || field["y"].int_value()!=-13 ||
            field["quality"].int_value()!=2 || saved["energy"].int_value()!=2)
            throw std::runtime_error("Missing durability, crop quality or meal duration");
        std::ofstream(file,std::ios::trunc)<<"{broken";
        Narusaka::StreetDemo replay(*world.level,world.level->getStoryUrl(),1996);
        Narusaka::Farm recovered(saves);
        recovered.bind(*world.level,replay.story());
        recovered.command({Action::Inventory});
        choose(recovered,7);
        const auto& inventory=replay.story().items();
        if (replay.story().money()!=5 || !inventory.count("apron") || inventory.at("apron").int_value()!=1 ||
            inventory.at("turnip_seed").int_value()!=6) throw std::runtime_error("Backup lost inventory, equipment or money");
        recovered.detach();
        fs::remove_all(saves);
        for (const auto* id : {"tomato","corn","cabbage","pumpkin"})
        {
            Narusaka::StreetDemo season(*world.level,world.level->getStoryUrl(),1996);
            auto& crops=season.story();
            const std::string seed=std::string(id)+"_seed";
            if (!crops.exchange({{seed,1}})) throw std::runtime_error(seed);
            Narusaka::Farm planting(saves);
            planting.bind(*world.level,crops);
            auto interact=[&](Narusaka::Farm& f,int frames) {
                f.tick(*world.level,0);
                f.command({Action::Interact});
                for (int i=0;i<frames;++i) f.tick(*world.level,.1f);
            };
            planting.command({Action::Local,GLFW_KEY_7});
            interact(planting,10);
            interact(planting,10);
            interact(planting,10);
            planting.detach();
            Narusaka::Farm harvest(saves);
            harvest.bind(*world.level,crops);
            for (int i=0;i<125;++i) harvest.tick(*world.level,.1f);
            interact(harvest,125);
            interact(harvest,10);
            if (!crops.items().count(id) || crops.items().at(id).int_value()!=1)
                throw std::runtime_error(std::string("Crop lost after reload: ")+id);
            harvest.detach();
            fs::remove_all(saves);
        }
        ctx.m_window_system.reset();
        world.player->setPosition({0,-7,0});
    }
    auto& manager = *ctx.m_world_manager;
    if (!manager.requestRoute("unknown") || manager.requestRoute("kitayama.enter"))
        throw std::runtime_error("Only the first request should be queued");
    manager.applyPendingRoute();
    if (manager.getCurrentActiveLevel().lock()!=world.level) throw std::runtime_error("Invalid route replaced level");
    for (bool inner : {false, true})
    {
        if (inner && !ctx.m_world_manager->switchLevel("asset/level/kitayama_inner.level.json"))
            throw std::runtime_error("Cannot enter inner Kitayama");
        auto level = ctx.m_world_manager->getCurrentActiveLevel().lock();
        if (inner)
            for (const auto& [id,obj] : level->getAllGObjects())
                if (obj->getName()!="Ritsu" && obj->tryGetComponent(AnimationComponent))
                    throw std::runtime_error("Surface animals leaked into inner world");
        auto player = level->getCurrentActiveCharacter().lock();
        auto* motor = player->getObject().lock()->tryGetComponent(MotorComponent);
        const auto start = player->getPosition();
        const float hall = inner ? 2.f : 11.f;
        if (inner && (start-Vector3(-8,-9,0)).length()>.01f) throw std::runtime_error("Wrong inner spawn");
        auto tick = [&] {
            level->tick(1.f/30);
            ctx.m_render_system->getSwapContext().getLogicSwapData().m_game_object_resource_desc.reset();
        };
        tick();
        // Measure the last second after both themes have had time to loop.
        auto mixEnergy = [&](int blocks) {
            float samples[2 * 4800];
            double energy = 0;
            for (; blocks > 0; --blocks)
            {
                if (!ctx.m_audio_system->mix(samples, 4800)) throw std::runtime_error("Offline mix failed");
                if (blocks <= 10)
                    for (float sample : samples) energy += sample * sample;
            }
            return energy;
        };
        if (mixEnergy(920) < 1)
            throw std::runtime_error(level->getLevelResUrl() + ": missing shrine music after loop");
        if (!inner)
        {
            Narusaka::ShrineMusic music;
            music.bind(*level, false);
            auto playing = [&](const char* definition) {
                for (const auto& [id,obj] : level->getAllGObjects())
                    if (obj->getDefinition() == definition)
                        if (auto* source = obj->tryGetComponent(AudioSourceComponent)) return source->isPlaying();
                return false;
            };
            auto check = [&](bool day, bool night) {
                if (playing("asset/objects/narusaka/KitayamaRuin.object.json") != day ||
                    playing("asset/objects/narusaka/KitayamaGrove.object.json") != night)
                    throw std::runtime_error("Wrong shrine themes during day/night transition");
            };
            check(true,false);
            music.tick(true,1.f);
            check(true,true);
            music.tick(false,1.f);
            check(true,false);
            music.tick(true,2.f);
            check(false,true);
            if (mixEnergy(1100) < 1) throw std::runtime_error("Missing night music after loop");
            music.tick(false,2.f);
            check(true,false);
            music.bind(*level,true);
            tick();
            check(false,true);
        }
        if (inner)
        {
            for (const auto& [id,obj] : level->getAllGObjects())
                if (auto* source = obj->tryGetComponent(AudioSourceComponent)) source->stop();
            if (mixEnergy(20) > .001) throw std::runtime_error("Surface music leaked into inner world");
        }
        for (bool leave : {false, true})
        {
            const int key = leave ? GLFW_KEY_S : GLFW_KEY_W;
            const float target = leave ? hall-6.f : hall;
            ctx.m_input_system->onKey(key,0,GLFW_PRESS,0);
            for (int i=0; i<450; ++i)
            {
                const auto pos=player->getPosition();
                if (leave ? pos.y<=target : pos.y>=target) break;
                tick();
                if (!motor->isGrounded() || std::abs(pos.z-player->getPosition().z)>.04f)
                    throw std::runtime_error("Lost footing on shrine stairs");
            }
            ctx.m_input_system->onKey(key,0,GLFW_RELEASE,0);
            for (int i=0; i<15; ++i) tick();
            const auto p=player->getPosition();
            if (std::abs(p.x-start.x)>.05f || std::abs(p.y-target)>.35f || std::abs(p.z-(leave ? 0.f : .72f))>.015f)
                throw std::runtime_error(level->getLevelResUrl()+" blocked: "+std::to_string(p.y)+", "+std::to_string(p.z));
        }
        std::cout << level->getLevelResUrl() << ": walked from spawn into hall and back outside\n";
        if (!inner)
        {
            Narusaka::RoomCatalog catalog;
            if (!catalog.load(ctx.m_asset_manager->getFullPath("asset"))) throw std::runtime_error("Missing rooms");
            const auto lot=std::find_if(catalog.rooms.begin(),catalog.rooms.end(),[](const auto& r){return r.plot && r.scene=="kitayama";});
            if (lot==catalog.rooms.end() || lot->x+lot->w/2>=0 || lot->y<=4) throw std::runtime_error("Missing western plot");
            Narusaka::RoomState house{*lot,Narusaka::residence(catalog,*lot,true)};
            Narusaka::RoomRuntime runtime;
            if (!runtime.bind(level,{},&house)) throw std::runtime_error("House preview failed");
            const Vector3 foot(lot->x,lot->y-.55f,0);
            player->setPosition(foot);
            player->getObject().lock()->tryGetComponent(TransformComponent)->setPosition(foot);
            motor->resetMotion(foot);
            tick();
            auto walk=[&](int key,float target,float height){
                const bool lateral=key==GLFW_KEY_A || key==GLFW_KEY_D;
                auto distance=[&]{const auto p=player->getPosition();return std::abs(target-(lateral?p.x:p.y));};
                ctx.m_input_system->onKey(key,0,GLFW_PRESS,0);
                for (int i=0;i<260 && distance()>.19f;++i) tick();
                ctx.m_input_system->onKey(key,0,GLFW_RELEASE,0);
                for (int i=0;i<12;++i) tick();
                const auto p=player->getPosition();
                if (!motor->isGrounded() || distance()>.16f || std::abs(p.z-height)>.05f)
                    throw std::runtime_error("House walk blocked: "+std::to_string(p.x)+", "+std::to_string(p.y)+", "+std::to_string(p.z));
            };
            walk(GLFW_KEY_W,lot->y+1,0);walk(GLFW_KEY_D,lot->x+2,0);walk(GLFW_KEY_W,lot->y+9,lot->height);
            walk(GLFW_KEY_S,lot->y+1,0);walk(GLFW_KEY_A,lot->x,0);walk(GLFW_KEY_S,foot.y,0);
            runtime.detach();
        }
    }

    namespace fs = std::filesystem;
    const auto dir = fs::temp_directory_path() / ("route-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directory(dir);
    const auto routes = dir / "routes.json", copy = dir / "copy.level.json";
    Json source;
    if (!ctx.m_asset_manager->loadJson("asset/level/kitayama.level.json",source))
        throw std::runtime_error("Cannot read fixture");
    auto fields = source.object_items();
    fields["routes_url"] = routes.string();
    if (!AssetManager::writeJson(copy,Json(std::move(fields)).dump()) || !manager.switchLevel(copy.string()))
        throw std::runtime_error("Cannot load renamed map");
    const auto original = manager.getCurrentActiveLevel().lock();
    const auto submit = [&](const char* json) {
        if (!AssetManager::writeJson(routes,json) || !manager.requestRoute("test") ||
            manager.getCurrentActiveLevel().lock()!=original)
            throw std::runtime_error("Route must be deferred");
        manager.applyPendingRoute();
    };
    submit(R"({"test":{"level":"asset/level/missing.level.json"}})");
    if (manager.getCurrentActiveLevel().lock()!=original || original->getCurrentActiveCharacter().expired())
        throw std::runtime_error("Broken destination unloaded source");
    submit(R"({"test":{"level":"asset/level/kitayama_inner.level.json"}})");
    const auto destination = manager.getCurrentActiveLevel().lock();
    if (destination->getLevelResUrl()!="asset/level/kitayama_inner.level.json" || !manager.requestRoute("test") ||
        !manager.switchLevel(copy.string())) throw std::runtime_error("Updated route not applied");
    manager.applyPendingRoute();
    if (manager.getCurrentActiveLevel().lock()->getLevelResUrl()!=copy.string())
        throw std::runtime_error("Stale request survived a host switch");
    fs::remove_all(dir);
}
