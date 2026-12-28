#include "story_session.h"
#include "appearance_watch.h"
#include "runtime/function/framework/component/mesh/mesh_component.h"
#include <fstream>
#include "test_world.h"
#include "runtime/function/audio/audio_system.h"
#include "runtime/function/render/environment.h"
#include "runtime/function/framework/component/animation/animation_component.h"
#include <algorithm>
#include <array>
#include <cmath>
#include "runtime/function/ui/ui_font.h"
#include <chrono>

using namespace Piccolo;
using namespace Narusaka;
using Action = StreetDemo::Action;
namespace fs = std::filesystem;

static void check(bool ok, const char* message)
{
    if (!ok) throw std::runtime_error(message);
}

int main(int argc, char** argv)
{
    NearbyTargets targets;
    targets.add("first",{1,0,0},true);
    targets.add("second",{2,0,0},false);
    check(targets.selectTarget("second") && targets.position().x==2,"Second resident not selected");
    targets.begin();
    targets.add("first",{1,0,0},true);
    check(!targets.finish() && targets.id()=="first" && !targets.selectTarget("second"),"Stale resident still selectable");
    if (argc != 2) return 1;
    Tests::TestWorld world(argv[1]);
    world.ctx.m_audio_system = std::make_shared<AudioSystem>(AudioSystem::Output::Offline);
    auto& level = *world.level;
    const auto root = fs::temp_directory_path() / ("story-session-" + level.getTimeOfDay() +
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    const auto& url = level.getStoryUrl();
    level.tick(.016f);
    {
        StorySession session(level,url,{});
        const auto& clock = session.demo().story();
        const bool night = level.getTimeOfDay()=="night";
        check(clock.dateTime()==(night ? "1996-04-06 20:00" : "1996-04-06 16:50"), "Wrong light clock at entry");
        check(clock.hasClue("chime")==night, "Night entry skipped the afternoon bell");
        const auto start = clock.hourOfDay();
        session.tick(level,.05f,Action::None);
        check(clock.hourOfDay()>start && clock.hourOfDay()<start+.001, "Lighting advanced in whole-minute steps");
        EnvironmentRes data;
        check(world.ctx.m_asset_manager->loadAsset("asset/global/narusaka.environment.json",data),"Missing light keys");
        EnvironmentState env;
        check(env.configure(std::move(data),float(start),night),"Invalid light curve");
        PDirectionalLight sun;
        AmbientLight ambient;
        env.sample(float(start),sun,ambient);
        check(env.lighting.x<.001f && env.lighting.y==(night ? 1.f : 0.f),"Wrong active sky or lamps");
        env.sample(7,sun,ambient);
        const auto mist = env.fog_color.w;
        check(sun.m_direction.x>0 && env.lighting.y==0,"No sunrise");
        env.sample(12,sun,ambient);
        check(sun.m_direction.z>.85f && env.fog_color.w<mist,"Noon mist did not clear");
        const auto noon=sun.m_color;
        const auto haze=env.fog_color.w;
        env.sample(12,sun,ambient,.5f,2);
        env.sample(12,sun,ambient,.5f,2);
        check(sun.m_color==noon*.5f && env.fog_color.w==haze*2,"Weather modifiers accumulated between frames");
        env.sample(18,sun,ambient);
        check(sun.m_direction.x<0 && sun.m_color.x>sun.m_color.z && env.lighting.y>0 && env.lighting.y<1,
              "Sunset or lamp fade missing");
        env.sample(20,sun,ambient);
        const auto evening = sun.m_color;
        check(env.lighting.y == 1.f, "Evening lights not fully on");
        env.sample(23.5f,sun,ambient);
        check(env.lighting.y > 0 && env.lighting.y < .5f && sun.m_color.z < evening.z,
              "Late night must dim the lamps and moonlight");
        env.sample(23.999f,sun,ambient);
        const auto last = env.fog_color;
        const auto lamps = env.lighting.y;
        env.sample(0,sun,ambient);
        check(std::abs(last.w-env.fog_color.w)<.0001f && std::abs(lamps-env.lighting.y)<.001f,"Midnight discontinuity");
    }
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    io.DisplaySize = {1280,720};
    loadUIFont(*world.ctx.m_config_manager,19);
    auto paint = [&](const StorySession& session) {
        ImGui::NewFrame();
        session.draw(50,40,680,410);
        auto& draw = *ImGui::GetForegroundDrawList();
        ImGui::Render();
        bool text = false;
        for (const auto& cmd : draw.CmdBuffer)
        {
            if (!cmd.ElemCount) continue;
            const auto& r = cmd.ClipRect;
            check(r.x>=50 && r.y>=40 && r.z<=730 && r.w<=450,"Overlay escaped embedded viewport");
        }
        for (const auto& v : draw.VtxBuffer)
            text |= v.col == rgba(251,245,226) || v.col == rgba(125,221,201);
        check(text,"Missing journal, prompt or dialogue text");
    };
    const auto place = [&](Vector3 p) {
        world.player->getObject().lock()->tryGetComponent(TransformComponent)->setPosition(p);
        world.player->setPosition(p);
        world.player->setRotation(Quaternion(0,0,0,1));
        level.tick(.016f);
    };
    auto act = [&](StorySession& session, Action action = Action::None) {
        session.tick(level,0,action);
        world.ctx.m_input_system->setGameplayBlocked(session.modal());
    };
    {
        AppearanceWatch appearance;
        appearance.bind(level);
        const auto& actors=level.getAllGObjects();
        const auto actor=std::find_if(actors.begin(),actors.end(),[](const auto& entry){return entry.second->getName()=="Nao";});
        auto* mesh=actor->second->tryGetComponent(MeshComponent);
        auto& queue=world.ctx.m_render_system->getSwapContext().getLogicSwapData().m_game_object_resource_desc;
        const auto changeSkin=[&](const Json& profiles,const char* expected){
            queue.reset();
            appearance.update(level,profiles,1);
            mesh->tick(0);
            check(queue && !queue->isEmpty(),"Appearance did not refresh its scene instance");
            const auto& part=queue->getNextProcessObject().parts()->front();
            check(fs::path(part.m_mesh_desc.m_mesh_file).filename()==expected,"Wrong mesh after appearance switch");
        };
        changeSkin(Json::object {{"Nao",Json::object {{"appearance","Ren"}}}},"Ren.mesh_bind.json");
        changeSkin({},"Nao.mesh_bind.json");
    }
    {
        fs::create_directories(root);
        const auto file=root/"preview.json", chapter=root/"chapter.json";
        std::ofstream(file) << R"({"initial":"start","sections":{"states":"chapter.json"}})";
        std::ofstream(chapter) << R"({"start":{"objective":"initial"}})";
        StorySession live(level,file.string(),{});
        check(live.demo().error().empty(),"Could not open split story");
        const auto replace=[&](const char* json,int offset){
            std::ofstream(chapter) << json;
            fs::last_write_time(chapter,fs::file_time_type::clock::now()+std::chrono::seconds(offset));
            live.tick(level,1.f,Action::None);
        };
        replace(R"({"start":{"objective":"changed"}})",1);
        check(live.demo().story().current()["objective"]=="changed","Live chapter update not applied");
        replace("{",2);
        check(live.demo().story().current()["objective"]=="changed","Broken hot reload discarded live state");
        replace(R"({"start":{"objective":"restored"}})",3);
        check(live.demo().story().current()["objective"]=="restored","Corrected chapter failed to reload");
    }
    {
        place({5,5.8f,0});
        StorySession shopping(level,url,{});
        act(shopping);
        const auto& story=shopping.demo().story();
        check(shopping.command({Controls::Action::Trade}),"Shop anchor not detected");
        if (level.getTimeOfDay()=="day")
        {
            check(shopping.modal(),"Open shop did not capture input");
            paint(shopping);
            const auto time=story.dateTime();
            shopping.tick(level,8,Action::None);
            check(story.dateTime()==time,"Clock advanced in shop");
            shopping.command({Controls::Action::Confirm});
            check(story.money()==88 && story.stock("general","postcard")==2 && story.items().at("postcard")==1 &&
                  story.quests().at("postcard")=="active","Purchase did not start the side quest");
            shopping.command({Controls::Action::Cancel});
            check(!shopping.modal(),"Shop retained controls");
            for (const auto& [_,object] : level.getAllGObjects())
                if (object->getName()=="Mio") place(object->tryGetComponent(TransformComponent)->getPosition()-Vector3(0,.85f,0));
            act(shopping,Action::Talk);
            act(shopping,Action::Confirm);
            check(story.quests().at("postcard")=="completed" && !story.items().count("postcard") &&
                  story.affection("Mio")==25 && story.hasClue("last_bus") && story.state()=="start",
                  "Side quest did not update inventory and relationship independently of main story");
            shopping.command({Controls::Action::Journal});
            paint(shopping);
            shopping.command({Controls::Action::Cancel});
            check(!shopping.modal(),"Journal retained controls");
            StoryRuntime restored;
            std::string error;
            if (!restored.load(story.definition(),error) || !restored.restore(story.snapshot(),error)) throw std::runtime_error(error);
            check(restored.money()==88 && restored.stock("general","postcard")==2 && restored.affection("Mio")==25,
                  "Economic state was lost on restore");
            check(restored.advance(40) && restored.weather()=="cloudy" && !restored.isNight(),"Missed timed weather");
            check(restored.advance(100) && restored.isNight() && !restored.buy("general","soda",error) && restored.money()==88,
                  "Closed trade charged the player");
            check(restored.advance(660) && restored.weather()=="clear" && !restored.isNight(),"Overnight weather failed");
        }
        else check(!shopping.modal() && story.money()==100,"Closed shop accepted trade");
    }
    const Vector3 shop {2.9f,.25f,0};
    place(shop);
    {
        StorySession preview(level,url,{});
        act(preview,Action::Talk);
        act(preview,Action::First);
        check(!preview.command({Controls::Action::Save}) && preview.demo().state()=="accepted", "Editor saved to player storage");
        StorySession session(level,url,root);
        act(session,Action::Talk);
        check(session.talking(), "Cannot talk before save");
        paint(session);
        session.command({Controls::Action::Journal});
        session.command({Controls::Action::Local,GLFW_KEY_2});
        session.command({Controls::Action::Save});
        act(session);
        paint(session);
        session.command({Controls::Action::Journal});
        act(session,Action::Next);
        act(session,Action::Confirm);
        check(session.demo().state()=="later", "Arrow choice did not decline");
        session.command({Controls::Action::Load});
        act(session);
        check(session.talking() && session.demo().state()=="start", "Dialogue slot did not restore");
        act(session,Action::First);
        check(session.demo().state()=="accepted", "Cannot continue restored dialogue");
        place({.85f,-2.15f,0});
        world.player->setRotation(Quaternion::IDENTITY);
        world.ctx.m_input_system->onKey(GLFW_KEY_E,0,GLFW_PRESS,0);
        level.tick(.016f);
        world.ctx.m_input_system->onKey(GLFW_KEY_E,0,GLFW_RELEASE,0);
        act(session);
        check(session.demo().state()=="heard", "Piano did not trigger checkpoint");
    }
    place(shop);
    StorySession restored(level,url,root);
    check(restored.modal() && !restored.talking(), "Resume prompt missing");
    paint(restored);
    restored.command({Controls::Action::Confirm});
    act(restored);
    check(!restored.modal() && restored.demo().state()=="heard" && world.player->getPosition().x<1.f,
          "Resume did not restore progress and player position");
    place(shop);
    act(restored,Action::Talk);
    act(restored,Action::Second);
    check(restored.demo().state()=="witness", "Lost clue required by second branch");
    std::shared_ptr<GObject> nao, aki;
    for (const auto& [id, actor] : level.getAllGObjects())
    {
        if (actor->getName()=="Nao") nao = actor;
        if (actor->getName()=="Aki") aki = actor;
    }
    auto position = [](const auto& actor) { return actor->template tryGetComponent<TransformComponent>()->getPosition(); };
    auto talk = [&](const auto& actor) {
        place(position(actor)+Vector3(0,-.85f,0));
        act(restored,Action::Talk);
        act(restored,Action::Talk);
    };
    talk(aki);
    world.ctx.m_audio_system->stopAll();
    talk(nao);
    auto* animation = nao->tryGetComponent(AnimationComponent);
    const auto& story = restored.demo().story();
    check(story.timeline().active() && restored.modal(),"Timeline did not take control");
    auto frames = [&](int count) {
        for (int i=0;i<count;++i)
        {
            level.tick(.1f);
            restored.tick(level,.1f,Action::None);
            world.ctx.m_render_system->getSwapContext().getLogicSwapData().m_game_object_resource_desc.reset();
        }
    };
    frames(7);
    auto& camera = world.ctx.m_render_system->getSwapContext().getLogicSwapData().m_camera_swap_data;
    const float middle = position(nao).x;
    check(middle>2.9f && middle<3.6f && animation->soloLayer()==1 && animation->paused(),"Walking action or position missing");
    check(camera && camera->m_view_matrix && camera->m_fov_x==52.f && story.timeline().opacity()>0,"Shot or fade missing");
    std::array<float,8192> sound {};
    check(world.ctx.m_audio_system->soundCount()==1 && world.ctx.m_audio_system->mix(sound.data(),4096) &&
          std::any_of(sound.begin(),sound.end(),[](float v){return std::abs(v)>.0001f;}),"Missing stage sound");
    restored.command({Controls::Action::Save});
    act(restored);
    frames(16);
    check(story.timeline().dialogue()["speaker"]=="Nao" && camera->m_fov_x==45.f,"Failed to pause at dialogue");
    paint(restored);
    restored.command({Controls::Action::Load});
    act(restored);
    check(std::abs(position(nao).x-middle)<.001f && !world.ctx.m_audio_system->soundCount(),"Rewind restarted audio or lost movement");
    frames(16);
    check(std::abs(position(nao).x-3.6f)<.001f && world.ctx.m_audio_system->soundCount()==1,"Wrong resumed pose or sound count");
    act(restored,Action::Confirm);
    frames(10);
    check(story.timeline().opacity()==1 && story.timeline().dialogue()["text"].is_string(),"Missing blackout narration");
    paint(restored);
    restored.command({Controls::Action::Resume});
    act(restored);
    check(story.timeline().opacity()==1 && story.timeline().dialogue().is_object(),"Lost dialogue on auto resume");
    act(restored,Action::Talk);
    frames(8);
    check(!restored.modal() && !animation->paused() && animation->soloLayer()==-1 && story.items().at("tape")==1,
          "Timeline failed to release control or duplicated reward");
    StorySession fresh(level,url,root);
    fresh.command({Controls::Action::Restart});
    act(fresh);
    check(!fresh.modal() && fresh.demo().state()=="start", "New game inherited progress");
    ImGui::DestroyContext();
    fs::remove_all(root);
}
