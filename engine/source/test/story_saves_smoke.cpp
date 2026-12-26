#include "runtime/core/log/log_system.h"
#include "runtime/core/meta/reflection/reflection_register.h"
#include "runtime/engine.h"
#include "runtime/function/character/character.h"
#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/function/framework/component/door/door_component.h"
#include "runtime/function/framework/component/motor/motor_component.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/story/story.h"
#include "runtime/function/story/story_saves.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/config_manager/config_manager.h"

#include <chrono>
#include <cmath>
#include <fstream>
#include <iterator>
#include <stdexcept>

using namespace Piccolo;
namespace fs = std::filesystem;

static void check(bool ok, const std::string& reason)
{
    if (!ok)
        throw std::runtime_error(reason);
}

// Use the level registry directly to exercise real transforms and interactions without a window or physics scene.
struct Street : Level
{
    std::shared_ptr<GObject> player, npc, door;

    explicit Street(bool reverse = false)
    {
        m_level_res_url = "street.level.json";
        const auto add = [this](const char* name) {
            ObjectInstanceRes instance;
            instance.m_definition = "actor.json";
            instance.m_name = name;
            auto object = getGObjectByID(createObject(instance)).lock();
            check(bool(object), "Cannot create actor");
            return object;
        };
        if (reverse)
            npc = add("Mio");
        player = add("Ritsu");
        if (!reverse)
            npc = add("Mio");
        m_current_active_character = std::make_shared<Character>(player);
        m_registry->emplace<MotorComponent>(player->entity()).postLoadResource(player);
        m_registry->emplace<AnimationComponent>(npc->entity());
        door = add("Gate");
        m_registry->emplace<DoorComponent>(door->entity());
        ProximityRes side;
        side.m_target = "Gate";
        side.m_duration = 1.f;
        for (int i : {1, -1})
        {
            const float direction = float(reverse ? -i : i);
            side.m_offset.x = direction * 2;
            side.m_center.x = direction * 5;
            m_interactions.add(side, door);
        }
    }

    void stepDoor(bool press)
    {
        m_interactions.tick({{-5, .5f, 0}, Vector3::NEGATIVE_UNIT_Y, nullptr}, press, .5f, false);
        door->tryGetComponent(TransformComponent)->tick(.5f);
    }
};

static void exercise(const fs::path& directory)
{
    StorySaves saves(directory);
    Street street;
    StoryRuntime story;
    std::string message;
    const std::string url = "story.json";
    const Json definition = Json::parse(R"({"initial":"meet","residents":{"Mio":{}},"states":{
        "meet":{"Mio":{"text":"见过这张照片吗？","next":"asked"}},"asked":{}}})", message);
    check(story.load(definition, message), message);
    check(!saves.exists(0) && !saves.load(0, url, story, street, message) && !message.empty(), "Missing autosave");
    check(!saves.save(-1, url, story, street, message) && !saves.save(4, url, story, street, message), "Slot range");
    const auto character = street.getCurrentActiveCharacter().lock();
    character->setPosition(Vector3(1, 2, 3));
    character->setRotation(Quaternion(0, 0, 0, 1));
    auto* npc = street.npc->tryGetComponent(TransformComponent);
    npc->setPosition(Vector3(7, 8, 0));
    npc->setRotation(Quaternion(.5f, .5f, .5f, .5f));
    npc->tick(0.f);
    street.setAlternateLayer(true);
    street.stepDoor(true);
    check(story.talk("Mio") && saves.save(0, url, story, street, message), message);
    check(saves.save(1, url, story, street, message), message);
    check(story.choose(-1) && story.advance(30), "Cannot advance fixture");
    street.setAlternateLayer(false);
    check(saves.save(0, url, story, street, message), message);
    check(saves.save(3, url, story, street, message), message);
    const auto current = story.snapshot();
    const auto primary = directory / "autosave.json";
    fs::remove(primary);
    check(saves.exists(0), "Backup-only slot disappeared");
    std::ofstream(primary) << "{broken";
    Street restored(true);
    auto* player = restored.player->tryGetComponent(TransformComponent);
    player->setPosition(Vector3(99, 99, 99));
    check(saves.load(0, url, story, restored, message) && message.find("备份") != std::string::npos, message);
    check(story.speaker() == "Mio" && restored.isAlternateLayer(), "Lost dialogue or world layer");
    check(restored.npc->tryGetComponent(TransformComponent)->getPosition() == Vector3(7, 8, 0), "NPC used transient ID");
    player->tick(0.f);
    check(player->getPosition() == Vector3(1, 2, 3) && player->getRotation().z == 1.f &&
          restored.player->tryGetComponent(MotorComponent)->getTargetPosition() == player->getPosition() &&
          restored.getCurrentActiveCharacter().lock()->getRotation().z == 1.f, "Stale buffered motion");
    auto* gate = restored.door->tryGetComponent(TransformComponent);
    check(gate->getPosition().x == -1.f, "Lost mid-sweep door position");
    restored.stepDoor(false);
    check(gate->getPosition().x == -2.f, "Door resumed on the wrong side");
    check(story.choose(-1) && story.state() == "asked", "Restored dialogue cannot continue");
    check(saves.load(3, url, story, restored, message) && story.snapshot() == current, "Manual slot overwritten");

    Json original;
    check(g_runtime_global_context.m_asset_manager->loadJson("saves/slot1.json", original), "Cannot read fixture slot");
    std::ifstream saved(directory / "slot1.json", std::ios::binary);
    const std::string bytes {std::istreambuf_iterator<char>(saved), std::istreambuf_iterator<char>()};
    saved.close();
    check(bytes.find("\n  \"actors\": {\n    \"Mio\": {") != std::string::npos &&
          bytes.find("日期时间") != std::string::npos, "Save is not indented UTF-8");
    check(original["version"].number_value() == 2 && original["_help"].is_object() &&
          original["actors"]["Mio"]["position"]["x"].number_value() == 7 &&
          original["actors"]["Mio"]["rotation"]["x"].number_value() == .5 &&
          original["actors"]["Ritsu"]["rotation"]["yaw_degrees"].number_value() == 180,
          "Missing editable poses or lost tilt");
    const auto corrupt = [&](const char* key, const Json& value) {
        auto data = original.object_items();
        data[key] = value;
        std::ofstream(directory / "slot1.json") << Json(data).dump();
        const auto before = story.snapshot();
        const auto revision = story.revision();
        player->setPosition(Vector3(10, 0, 0));
        player->tick(0.f);
        check(!saves.load(1, url, story, restored, message) && !message.empty(), "Accepted invalid session");
        check(story.snapshot() == before && story.revision() == revision && !restored.isAlternateLayer() &&
              player->getPosition().x == 10.f && gate->getPosition().x == -1.f, "Partial restore after error");
    };
    corrupt("story_url", "unrelated.json");
    corrupt("level", "other.level.json");
    corrupt("story", Json::object {});
    corrupt("doors", Json::object {{"Gate", Json::object {}}});
    auto actors = original["actors"].object_items();
    auto mio = actors["Mio"].object_items();
    mio["rotation"] = Json::object {{"w", 0}, {"x", 0}, {"y", 0}, {"z", 0}};
    actors["Mio"] = mio;
    corrupt("actors", actors);
    check(message.find("actors.Mio.rotation") != std::string::npos, message);
    mio["rotation"] = Json::object {{"yaw_degrees", "90"}};
    actors["Mio"] = mio;
    corrupt("actors", actors);
    check(message.find("actors.Mio.rotation.yaw_degrees") != std::string::npos, message);
    mio["rotation"] = Json::object {{"yaw_degrees", 90}};
    mio["position"] = Json::object {{"x", 4}, {"y", 10000001}, {"z", 0}};
    actors["Mio"] = mio;
    corrupt("actors", actors);
    check(message.find("actors.Mio.position.y") != std::string::npos, message);

    auto edited = original.object_items();
    edited.erase("_help");
    mio["position"] = Json::object {{"x", 4}, {"y", -2}, {"z", 0}};
    actors["Mio"] = mio;
    edited["actors"] = actors;
    std::ofstream(directory / "slot1.json") << Json(edited).dump();
    Street modified;
    StoryRuntime resumed = story;
    check(saves.load(1, url, resumed, modified, message), message);
    auto* moved = modified.npc->tryGetComponent(TransformComponent);
    check(moved->getPosition() == Vector3(4, -2, 0) && std::abs(moved->getRotation().w - .707107f) < .00001f &&
          std::abs(moved->getRotation().z - .707107f) < .00001f, "Edited pose not restored");

    edited["version"] = 1;
    edited["actors"] = Json::object {{"Mio", Json::array {8, 9, 1, .5, .5, .5, .5}},
                                    {"Ritsu", Json::array {0, 0, 0, 1, 0, 0, 0}}};
    std::ofstream(directory / "slot1.json") << Json(edited).dump();
    check(saves.load(1, url, resumed, modified, message) && moved->getPosition() == Vector3(8, 9, 1) &&
          moved->getRotation().x == .5f, "Cannot load legacy pose");
    check(saves.save(1, url, resumed, modified, message), message);
    std::ofstream(directory / "slot1.json") << "{broken";
    check(saves.load(1, url, resumed, modified, message) && message.find("备份") != std::string::npos &&
          message.find("JSON") != std::string::npos, "Lost v1 backup or primary diagnostic");

    // A fresh process saving over a semantically broken primary must not overwrite its good backup.
    auto damaged = original.object_items();
    damaged["doors"] = Json::object {};
    std::ofstream(primary) << Json(damaged).dump();
    check(StorySaves(directory).save(0, url, story, restored, message), message);
    fs::remove(primary);
    check(saves.load(0, url, story, restored, message) && story.speaker() == "Mio", "Destroyed last usable backup");
    fs::create_directory(directory / "slot3.json.bak");
    check(!saves.save(3, url, story, restored, message) && saves.load(3, url, story, restored, message) &&
          story.snapshot() == current, "Failed backup destroyed the primary");
}

int main()
{
    const auto root = fs::temp_directory_path() /
                      ("story-saves-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(root);
    std::ofstream(root / "test.ini") << "BinaryRootFolder=.\n";
    std::ofstream(root / "actor.json") << R"({"components":[{"$typeName":"TransformComponent","$context":{}}]})";
    Reflection::TypeMetaRegister::metaRegister();
    g_is_editor_mode = false;
    auto& ctx = g_runtime_global_context;
    ctx.m_logger_system = std::make_shared<LogSystem>();
    ctx.m_config_manager = std::make_shared<ConfigManager>();
    ctx.m_config_manager->initialize(root / "test.ini");
    ctx.m_asset_manager = std::make_shared<AssetManager>();
    exercise(root / "saves");
    ctx.shutdownSystems();
    Reflection::TypeMetaRegister::metaUnregister();
    fs::remove_all(root);
}
