#include "test_world.h"
#include "runtime/function/audio/audio_system.h"
#include "runtime/function/framework/component/door/door_component.h"
#include <algorithm>
#include <cmath>

using namespace Piccolo;

int main(int argc, char** argv)
{
    if (argc != 2 && argc != 3)
        return 1;
    Narusaka::Tests::TestWorld world(argv[1]);
    auto& level = *world.level;
    auto& audio = world.ctx.m_audio_system;
    audio = std::make_shared<AudioSystem>(AudioSystem::Output::Offline);
    const auto tick = [&] { level.tick(1.f / 60.f); };
    const auto press = [&] {
        world.ctx.m_input_system->onKey(GLFW_KEY_E, 0, GLFW_PRESS, 0);
        tick();
        world.ctx.m_input_system->onKey(GLFW_KEY_E, 0, GLFW_RELEASE, 0);
    };
    tick();
    press();
    if (audio->soundCount() || !level.getInteractionPrompt().empty())
        throw std::runtime_error("Piano activated at spawn");
    const auto& lights = world.ctx.m_render_system->getSwapContext().getLogicSwapData().m_point_lights;
    const auto count = lights.size();
    if (count <= 15)
        throw std::runtime_error("Missing lamps for the evening transition");
    level.setAlternateLayer(true);
    tick();
    if (!lights.empty())
        throw std::runtime_error("Lights did not switch off");
    level.setAlternateLayer(false);
    tick();
    if (lights.size() != count)
        throw std::runtime_error("Lights did not recover");

    for (const auto& record : level.getAllGObjects())
        if (record.second->getName() == "Piano" && record.second->tryGetComponent(DoorComponent))
            throw std::runtime_error("Piano incorrectly bound as door");
    const Vector3 pos(.85f, -2.15f, 0.f);
    world.player->getObject().lock()->tryGetComponent(TransformComponent)->setPosition(pos);
    world.player->setPosition(pos);
    // A nearer point behind us must not steal focus from a visible point ahead.
    InteractionSystem probes;
    ProximityRes probe;
    probe.m_radius = 3;
    probe.m_prompt = "Inspect";
    probe.m_center = {-4,-3.4f,0};
    probe.m_id = "behind";
    probes.add(probe, {});
    probe.m_center = {-4,-5,0};
    probe.m_id = "behind-door";
    probes.add(probe, {});
    const InteractionView view {{-4,-3.6f,0}, Vector3::NEGATIVE_UNIT_Y, world.scene.get()};
    probes.tick(view, true, 0, false);
    if (!probes.events().empty() || !probes.prompt().empty()) throw std::runtime_error("Reached through closed door");
    probe.m_center = {-4,-4,0};
    probe.m_id = "front";
    probes.add(probe, {});
    probes.tick(view, true, 0, false);
    if (probes.events().size()!=1 || probes.events().front().id!="front") throw std::runtime_error("Wrong focus");
    probe.m_center={-4,-4.1f,0};
    probe.m_id="other";
    probe.m_prompt="Other";
    probes.add(probe,{});
    probes.beginFrame();
    probes.tick(view,false,0,false);
    if (probes.targets().size()!=2 || !probes.selectTarget("other") || probes.targetPrompt()!="Other")
        throw std::runtime_error("Cannot select second visible target");
    probes.beginFrame();
    probes.tick(view,true,0,false);
    if (probes.events().size()!=1 || probes.events().front().id!="other") throw std::runtime_error("Used nearest instead of selection");
    probes.beginFrame();
    probes.tick({{-4,-4.05f,0},Vector3::UNIT_Y,nullptr},true,0,false);
    if (!probes.events().empty() || probes.selectTarget("other")) throw std::runtime_error("Stale interaction was retargeted");
    tick();
    tick();
    for (const auto rotation : {world.player->getRotation(), Quaternion(0,0,0,1)})
    {
        world.player->setRotation(rotation);
        press();
        if (!level.getInteractionPrompt().empty() || audio->soundCount()) throw std::runtime_error("Played side or rear piano");
    }
    world.player->setRotation(Quaternion::IDENTITY);
    tick();
    if (level.getInteractionPrompt().find("[E]  Play") != 0)
        throw std::runtime_error("Missing piano prompt");
    audio->setListener(pos, {0.f,-1.f,0.f});
    std::vector<float> previous, block(24000);
    for (int key = 21; key <= 108; ++key)
    {
        const auto id = audio->play("asset/audio/piano/" + std::to_string(key) + ".flac");
        if (!id || !audio->mix(block.data(), block.size()/2) ||
            std::none_of(block.begin(), block.end(), [](float v) { return std::abs(v) > .01f; }))
            throw std::runtime_error("Missing or silent piano key " + std::to_string(key));
        audio->stop(id);
    }
    for (int i = 0; i < 10; ++i)
    {
        press();
        const auto& events = level.getInteractionEvents();
        if (events.size() != 1 || events.front().id != "piano_main" ||
            events.front().kind != InteractionEvent::Kind::Inspect || audio->soundCount() != 1)
            throw std::runtime_error("Expected one piano event and one voice");
        if (!audio->mix(block.data(), block.size()/2) || block == previous ||
            std::none_of(block.begin(), block.end(), [](float v) { return std::abs(v) > .002f; }))
            throw std::runtime_error("Silent or repeated note");
        previous = block;
        tick();
        if (!events.empty())
            throw std::runtime_error("Piano repeated without input");
    }
    g_is_editor_mode = true;
    tick();
    if (audio->soundCount())
        throw std::runtime_error("Leaked a playing note into edit mode");
}
