#include "runtime/function/story/story_saves.h"

#include "runtime/core/meta/json_format.h"
#include "runtime/function/character/character.h"
#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/function/framework/component/motor/motor_component.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/story/story.h"
#include "runtime/resource/asset_manager/asset_manager.h"

#include <cmath>
#include <fstream>
#include <map>
#include <utility>

namespace Piccolo
{
    namespace
    {
        namespace fs = std::filesystem;
        constexpr size_t max_bytes = 16 * 1024 * 1024;
        constexpr float max_coordinate = 1.e7f;
        constexpr double half_angle_degrees = 360.0 / 3.14159265358979323846;

        const Json& saveGuide()
        {
            static const Json guide = Json::object {
                {"_help", "编辑前请备份，保存为 UTF-8 JSON。本说明可删除；请保留版本、关卡、剧情路径和角色名称。"},
                {"actors", "position 是世界坐标（米）。rotation 用 yaw_degrees 表示绕 Z 轴的角度，0 朝 -Y，90 朝 +X；倾斜时改用单位四元数 w、x、y、z，二者不可混用。"},
                {"story.time", "日期时间格式 YYYY-MM-DD HH:MM，例如 1996-04-06 18:30。不得早于开局；改时间不会补触发跳过的事件。"},
                {"story.flags", "标记名对应 true 或 false，不加引号。"},
                {"story.routines", "按人物名记录时段 id、下一路点 next_point（从 0 开始）和等待秒数 wait_seconds。可删除整个字段，按当前时间重新排班。"},
                {"story.timeline", "演出进度 playback.time 以秒计。对话暂停位置和走位起点需与原编排一致；删除 timeline 可取消续演，保留当前角色位置。"},
                {"story.quests", "任务 ID 对应 active（进行中）、completed（已完成）或 failed（失败）。删除该条表示未接取。"},
                {"story.items", "物品 ID 对应持有数量（1 至 2147483647 的整数）。清空某种物品请删除该条，不要填 0。"},
                {"story.clues", "线索 ID 数组，不可重复。任务、物品和线索 ID 须在剧情中定义。"}};
            return guide;
        }

        bool validSlot(int slot) { return slot >= 0 && slot <= 3; }
        std::string label(int slot) { return slot ? "存档 " + std::to_string(slot) : "自动存档"; }
        fs::path filename(int slot) { return slot ? "slot" + std::to_string(slot) + ".json" : "autosave.json"; }

        bool fail(std::string& message, std::string reason)
        {
            message = std::move(reason);
            return false;
        }

        struct Actor
        {
            GObject* object;
            TransformComponent* transform;
            Vector3 position;
            Quaternion heading;

            bool valid() const
            {
                const float norm = heading.w * heading.w + heading.x * heading.x + heading.y * heading.y +
                                   heading.z * heading.z;
                return std::abs(position.x) <= max_coordinate && std::abs(position.y) <= max_coordinate &&
                       std::abs(position.z) <= max_coordinate && std::abs(norm - 1.f) < 0.01f;
            }

            Json encode() const
            {
                Json rotation;
                if (heading.x == 0 && heading.y == 0)
                {
                    // q and -q represent the same rotation. Keep the angle in [-180, 180].
                    const double yaw = std::atan2(double(heading.z), double(heading.w)) * half_angle_degrees;
                    rotation = Json::object {{"yaw_degrees", std::remainder(yaw, 360.0)}};
                }
                else
                    rotation = Json::object {{"w", heading.w}, {"x", heading.x}, {"y", heading.y}, {"z", heading.z}};
                return Json::object {{"position", Json::object {{"x", position.x}, {"y", position.y}, {"z", position.z}}},
                                     {"rotation", rotation}};
            }

            bool decode(const Json& pose, bool legacy, const std::string& name, std::string& error)
            {
                const auto reject = [&](const std::string& reason) { return fail(error, "actors." + name + reason); };
                const auto number = [](const Json& value, float& out) {
                    const double n = value.number_value();
                    if (!value.is_number() || !(std::abs(n) <= max_coordinate))
                        return false;
                    out = static_cast<float>(n);
                    return true;
                };
                if (legacy)
                {
                    const auto& values = pose.array_items();
                    if (values.size() != 7)
                        return reject("：旧版存档需要 [x, y, z, qw, qx, qy, qz]");
                    float numbers[7];
                    for (size_t i = 0; i < 7; ++i)
                        if (!number(values[i], numbers[i]))
                            return reject("[" + std::to_string(i) + "]：数值无效或越界");
                    position = Vector3(numbers[0], numbers[1], numbers[2]);
                    heading = Quaternion(numbers[3], numbers[4], numbers[5], numbers[6]);
                    return valid() || reject("：朝向必须是单位四元数");
                }
                if (!pose.is_object())
                    return reject("：缺少角色或格式错误，需要 position 和 rotation 对象");
                const auto& point = pose["position"];
                const auto coordinate = [&](const char* axis, float& component) {
                    return number(point[axis], component) ||
                           reject(std::string(".position.") + axis + "：应为 -10000000 至 10000000 的数字");
                };
                if (!coordinate("x", position.x) || !coordinate("y", position.y) || !coordinate("z", position.z))
                    return false;
                const auto& rotation = pose["rotation"];
                if (rotation.object_items().count("yaw_degrees"))
                {
                    const auto& yaw = rotation["yaw_degrees"];
                    if (!yaw.is_number() || !std::isfinite(yaw.number_value()) || rotation.object_items().size() != 1)
                        return reject(".rotation.yaw_degrees：应为有限数字，不可与其他旋转字段混用");
                    const double half = std::remainder(yaw.number_value(), 360.0) / half_angle_degrees;
                    heading = Quaternion(float(std::cos(half)), 0.f, 0.f, float(std::sin(half)));
                    return true;
                }
                if (rotation.object_items().size() != 4 || !number(rotation["w"], heading.w) ||
                    !number(rotation["x"], heading.x) || !number(rotation["y"], heading.y) ||
                    !number(rotation["z"], heading.z) || !valid())
                    return reject(".rotation：需要 yaw_degrees 角度或单位四元数 w、x、y、z");
                return true;
            }

            void apply() const
            {
                auto& pose = transform->getTransform();
                pose.m_position = position;
                pose.m_rotation = heading;
                transform->tick(0.f);
                // Keep the pose pending for the next frame's render submission as well.
                transform->getTransform();
                if (auto* motor = object->tryGetComponent(MotorComponent))
                    motor->resetMotion(position);
                if (auto* animation = object->tryGetComponent(AnimationComponent))
                    animation->setLocomotionRatio(0.f);
            }
        };

        struct Session
        {
            const Level& level;
            const std::string& url;
            std::shared_ptr<Character> character;
            std::shared_ptr<GObject> player;
            std::map<std::string, Actor> actors;

            Session(const Level& scene, const std::string& story_url) :
                level(scene), url(story_url), character(scene.getCurrentActiveCharacter().lock()),
                player(character ? character->getObject().lock() : nullptr)
            {}

            bool collect(int slot, const StoryRuntime& story, std::string& error)
            {
                if (!validSlot(slot))
                    return fail(error, "存档槽无效，请选择自动存档或 1 至 3 号存档");
                if (url.empty() || level.getLevelResUrl().empty() || !story.definition().is_object())
                    return fail(error, "请先加载关卡和剧情");
                if (!level.getStoryUrl().empty() && level.getStoryUrl() != url)
                    return fail(error, "当前剧情与关卡配置不符，请重新加载关卡");
                if (character && !player)
                    return fail(error, "找不到玩家，请重新加载关卡");
                for (const auto& record : level.getAllGObjects())
                {
                    auto* object = record.second.get();
                    const bool active = object == player.get();
                    if (!active && !object->tryGetComponentConst(AnimationComponent))
                        continue;
                    auto* pose = object->tryGetComponent(TransformComponent);
                    if (!pose)
                        continue;
                    const auto& name = object->getName();
                    // Character movement and camera yaw can be one phase ahead of the committed transform.
                    Actor actor {object, pose, active ? character->getPosition() : pose->getPosition(),
                                 active ? character->getRotation() : pose->getRotation()};
                    // A pitched first-person view produces a foreshortened XY projection in Character.
                    // Save yaw from the actual forward vector, not the non-unit projected quaternion.
                    const auto* camera = active ? object->tryGetComponentConst(CameraComponent) : nullptr;
                    if (camera && camera->getCameraMode() == CameraMode::first_person)
                    {
                        const Vector3 forward = camera->getForward();
                        const float yaw = std::atan2(forward.x, -forward.y);
                        actor.heading = Quaternion(std::cos(yaw * .5f), 0.f, 0.f, std::sin(yaw * .5f));
                    }
                    if (name.empty() || !actors.emplace(name, actor).second)
                        return fail(error, "请为每个角色指定唯一的非空名称：" + name);
                }
                return true;
            }

            bool capture(const StoryRuntime& story, Json& data, std::string& error) const
            {
                const auto* motor = player ? player->tryGetComponentConst(MotorComponent) : nullptr;
                if (motor && !motor->isGrounded())
                    return fail(error, "请在角色落地后再存档");
                Json::object poses;
                for (const auto& [name, actor] : actors)
                {
                    if (!actor.valid())
                        return fail(error, "角色的位置或朝向异常，未保存：" + name);
                    poses.emplace(name, actor.encode());
                }
                const Json doors = level.interactions().snapshotDoors();
                if (!doors.is_object())
                    return fail(error, "门的状态异常，请重新加载关卡");
                data = Json::object {{"_help", saveGuide()}, {"version", 2}, {"level", level.getLevelResUrl()}, {"story_url", url},
                                     {"story", story.snapshot()}, {"alternate", level.isAlternateLayer()},
                                     {"player", player ? player->getName() : ""}, {"actors", std::move(poses)},
                                     {"doors", doors}, {"door_count", int(doors.object_items().size())}};
                return true;
            }

            bool stage(Json& data, StoryRuntime& staged, std::string& error)
            {
                if (!data["alternate"].is_bool())
                    return fail(error, "alternate：世界层应为 true 或 false");
                if (!data["player"].is_string() || data["player"].string_value() != (player ? player->getName() : ""))
                    return fail(error, "player：玩家名称与关卡不符");
                const auto& poses = data["actors"];
                if (!poses.is_object())
                    return fail(error, "actors：需要以角色名称为键的对象");
                const bool legacy = data["version"].number_value() == 1;
                for (auto& [name, actor] : actors)
                    if (!actor.decode(poses[name], legacy, name, error))
                        return false;
                if (poses.object_items().size() != actors.size())
                    return fail(error, "actors：包含关卡中不存在的角色");
                if (!data["story"].is_object())
                    return fail(error, "story：需要剧情存档对象");
                // A district can add its first interactive doors to a previously doorless map.
                // Only upgrade the old empty snapshot, never a partial or damaged new one.
                if (staged.definition()["legacy_no_doors"].bool_value() && !data.object_items().count("door_count") &&
                    data["doors"].is_object() && data["doors"].object_items().empty())
                {
                    auto defaults = level.interactions().snapshotDoors().object_items();
                    for (auto& [name, door] : defaults)
                        door = Json::object {{"side",door["side"]},{"open",false},{"blocked",false},{"progress",0},{"idle",0}};
                    auto upgraded = data.object_items();
                    upgraded["doors"] = std::move(defaults);
                    data = std::move(upgraded);
                }
                return staged.restore(data["story"], error);
            }

            void apply(Level& scene, const Json& data) const
            {
                scene.setAlternateLayer(data["alternate"].bool_value());
                for (const auto& entry : actors)
                    entry.second.apply();
                if (character)
                {
                    // Rebind to invalidate Character's delayed rotation, not just its current heading.
                    character->setObject(player);
                    if (auto* camera = player->tryGetComponent(CameraComponent))
                        camera->restoreHeading(character->getRotation());
                }
            }
        };

        enum class Read { missing, unreadable, corrupt, incompatible, ready };

        Read readSession(const fs::path& path, const Session& session, Json& data, std::string& bytes, std::string& error)
        {
            std::error_code ec;
            if (!fs::exists(path, ec) && !ec)
            {
                error = "尚未保存";
                return Read::missing;
            }
            const auto size = fs::file_size(path, ec);
            if (ec || size > max_bytes)
            {
                error = "无法读取或文件过大，请检查文件和权限：" + path.u8string();
                return Read::unreadable;
            }
            std::ifstream input(path, std::ios::binary);
            bytes.resize(static_cast<size_t>(size));
            if (!input.read(bytes.data(), static_cast<std::streamsize>(size)))
            {
                error = "读取失败，请检查文件权限：" + path.u8string();
                return Read::unreadable;
            }
            error.clear();
            data = Json::parse(bytes, error);
            if (!error.empty())
            {
                error = "JSON 格式错误：" + error;
                return Read::corrupt;
            }
            if (!data["version"].is_number() || !data["level"].is_string() || !data["story_url"].is_string())
            {
                error = "存档需要数字 version 和字符串 level、story_url";
                return Read::corrupt;
            }
            const auto version = data["version"].number_value();
            if (version != 1 && version != 2)
                error = "version：只支持版本 1 或 2";
            else if (data["level"].string_value() != session.level.getLevelResUrl())
                error = "level：与当前关卡不匹配";
            else if (data["story_url"].string_value() != session.url)
                error = "story_url：与当前剧情不匹配";
            else
                return Read::ready;
            return Read::incompatible;
        }
    } // namespace

    StorySaves::StorySaves(std::filesystem::path directory) : m_directory(std::move(directory)) {}

    bool StorySaves::exists(int slot) const
    {
        if (!validSlot(slot))
            return false;
        auto path = m_directory / filename(slot);
        std::error_code ec;
        return fs::is_regular_file(path, ec) || fs::is_regular_file(path += ".bak", ec);
    }

    bool StorySaves::save(int slot, const std::string& story_url, const StoryRuntime& story, const Level& level,
                          std::string& message)
    {
        Session session(level, story_url);
        Json data;
        if (!session.collect(slot, story, message) || !session.capture(story, data, message))
            return false;
        std::string bytes;
        formatJson(data, bytes);
        if (bytes.size() >= max_bytes)
            return fail(message, "存档超过 16 MB，请检查剧情数据");
        std::error_code ec;
        fs::create_directories(m_directory, ec);
        if (ec)
            return fail(message, "无法创建存档目录，请检查权限：" + m_directory.u8string());
        const auto path = m_directory / filename(slot);
        auto backup = path;
        backup += ".bak";
        Json previous;
        std::string old_bytes;
        const auto status = readSession(path, session, previous, old_bytes, message);
        if (status == Read::unreadable || status == Read::incompatible)
            return false;
        // Never rotate a damaged primary over the last usable backup, even after restarting the game.
        if (status == Read::ready)
        {
            StoryRuntime staged = story;
            // writeJson supplies the trailing newline.
            if (!old_bytes.empty() && old_bytes.back() == '\n')
                old_bytes.pop_back();
            if (session.stage(previous, staged, message) && level.interactions().validateDoors(previous["doors"], message) &&
                !AssetManager::writeJson(backup, old_bytes))
                return fail(message, "备份失败，已保留原存档，请检查磁盘空间和权限：" + backup.u8string());
        }
        if (!AssetManager::writeJson(path, bytes))
            return fail(message, "写入失败，请检查磁盘空间和权限：" + path.u8string());
        message = label(slot) + "已保存 · " + story.dateTime();
        return true;
    }

    bool StorySaves::load(int slot, const std::string& story_url, StoryRuntime& story, Level& level, std::string& message)
    {
        Session session(level, story_url);
        if (!session.collect(slot, story, message))
            return false;
        auto path = m_directory / filename(slot);
        std::string primary_error, bytes;
        for (bool backup : {false, true})
        {
            if (backup)
                path += ".bak";
            Json data;
            const auto status = readSession(path, session, data, bytes, message);
            if (status == Read::ready)
            {
                StoryRuntime staged = story;
                // Door restore validates every driver before committing. No fallible operations follow it.
                if (session.stage(data, staged, message) && level.restoreDoors(data["doors"], message))
                {
                    session.apply(level, data);
                    story = std::move(staged);
                    message = label(slot) + (backup ? "已从备份恢复 · " : "已读取 · ") + story.dateTime();
                    if (backup)
                        message += "；主存档：" + primary_error;
                    return true;
                }
            }
            if (!backup)
            {
                primary_error = label(slot) + "：" + message;
                if (status == Read::incompatible)
                    break;
            }
            else if (status != Read::missing)
                primary_error += "；备份：" + message;
        }
        return fail(message, std::move(primary_error));
    }
} // namespace Piccolo
