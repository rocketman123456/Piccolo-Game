#include "street_demo.h"
#include "test_world.h"
#include "runtime/function/audio/audio_system.h"
#include "runtime/function/render/render_camera.h"
#include "runtime/function/ui/ui_font.h"
#include "runtime/function/ui/world_overlay.h"
#include <array>
#include <cmath>

using namespace Piccolo;
using Demo = Narusaka::StreetDemo;

static void check(bool ok, const char* detail)
{
    if (!ok) throw std::runtime_error(detail);
}

int main(int argc, char** argv)
{
    if (argc != 2) return 1;
    Narusaka::Tests::TestWorld world(argv[1]);
    auto& level = *world.level;
    level.tick(.016f);
    Demo demo(level, level.getStoryUrl(), 1996);
    check(demo.error().empty(), demo.error().c_str());
    RenderCamera camera;
    camera.setAspect(16.f/9);
    camera.lookAt({-4.4f,0,1.46f},{0,0,1.46f},Vector3::UNIT_Z);
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = {1440,900};
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    loadUIFont(*world.ctx.m_config_manager,19);
    const Vector2 origin(80,70), size(1280,720);
    AudioSystem audio(AudioSystem::Output::Offline);
    const auto paint = [&] {
        ImGui::NewFrame();
        auto& draw = *ImGui::GetForegroundDrawList();
        drawSoundSources(draw,audio,camera,origin,size);
        demo.drawChatter(camera,origin,size);
        ImGui::Render();
        // Both markers have a downward tip anchored at the projected world point.
        Vector2 tip(-1,-1);
        for (const auto& v : draw.VtxBuffer)
        {
            check(v.pos.x >= origin.x && v.pos.y >= origin.y && v.pos.x <= origin.x+size.x &&
                  v.pos.y <= origin.y+size.y, "Escaped scene viewport");
            if (v.pos.y > tip.y) tip = {v.pos.x,v.pos.y};
        }
        return tip;
    };
    const char* clip = "asset/audio/footsteps/Fantozzi-StoneL1.flac";
    audio.setListener({0,0,1.46f},Vector3::UNIT_X);
    const auto flat = audio.play(clip);
    const auto behind = audio.play(clip,false,1,Vector3(-9,0,0));
    check(flat && behind && paint().x < 0, "2D or offscreen voice created a label");
    audio.stopAll();
    const auto id = audio.play(clip,false,.4f,Vector3(2,2,0));
    const auto leftTip = paint();
    check(id && leftTip.x < 720 && leftTip.x > 80, "Missing left speaker");
    audio.setPosition(id,{2,-2,0});
    check(paint().x > 720, "Moving source did not move its marker");
    audio.setVolume(id,0);
    check(paint().x < 0, "Muted sound has a marker");
    audio.stop(id);
    check(paint().x < 0, "Stopped sound has a marker");
    for (float y : {-2.f, 2.f})
    {
        check(audio.play(clip,false,.4f,Vector3(0,y,0)), "Footstep unavailable");
        std::array<float,2048> block;
        double left = 0, right = 0;
        for (int i=0; i<20; ++i)
        {
            check(audio.mix(block.data(),1024), "Offline mix failed");
            for (size_t j=0; j<block.size(); j+=2)
            {
                left += std::abs(block[j]);
                right += std::abs(block[j+1]);
            }
        }
        check(y > 0 ? left > right * 1.5 : right > left * 1.5, "Footstep pan reversed or too faint");
        check(paint().x < 0, "Natural completion left a marker before collection");
        audio.tick();
    }
    const auto advance = [&](int frames) {
        while (frames--)
        {
            level.tick(.1f);
            demo.tick(level,.1f,Demo::Action::None);
        }
    };
    const auto& chat = demo.story().definition()["chatter"][0];
    const auto checkSpeaker = [&](const char* key) {
        const auto tip = paint();
        for (const auto& [id, object] : level.getAllGObjects())
            if (object->getName() == chat[key].string_value())
            {
                auto p = object->tryGetComponent(TransformComponent)->getPosition();
                p.z += 2.04f;
                auto target = projectLabel(camera.getPersProjMatrix()*camera.getViewMatrix(),p,origin,size);
                check(target && (tip-*target).length() < 3, "Speech bubble missing or anchored to wrong speaker");
                return;
            }
        throw std::runtime_error("Missing speaker");
    };
    advance(11);
    checkSpeaker("a");
    advance(27);
    checkSpeaker("b");
    demo.toggleMap();
    check(paint().x < 0, "Speech covered the overview map");
    demo.toggleMap();
    advance(27*int(chat["lines"].array_items().size()-1));
    check(paint().x < 0 && !demo.talking(), "Idle conversation persisted or took player input");
    ImGui::DestroyContext();
}
