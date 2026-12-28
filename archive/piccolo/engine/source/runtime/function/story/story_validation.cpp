#include "runtime/function/story/story.h"
#include "runtime/function/story/story_detail.h"
#include "runtime/function/story/story_asset.h"

#include <utility>

namespace Piccolo
{
    namespace
    {
        using namespace StoryDetail;

        struct Validator
        {
            const Json& root;
            std::vector<std::string> errors;

            void fail(const std::string& path, const std::string& message) { errors.push_back(path + "：" + message); }

            void field(const Json& parent, const std::string& path, const std::string& key, Json::Type type)
            {
                if (has(parent, key) && parent[key].type() != type)
                {
                    constexpr const char* types[] = {"空值", "数字", "布尔值", "字符串", "数组", "对象"};
                    fail(path + key, std::string("应为") + types[type]);
                }
            }

            void link(const Json& value, const std::string& path, const std::string& catalog)
            {
                if (!identifier(value.string_value()) || !has(root[catalog], value.string_value()))
                    fail(path, "请引用 " + catalog + " 中已有的 ID：" + value.dump());
            }

            void effects(const Json& value, const std::string& path, bool guard = false, bool schedule = false)
            {
                if (value.is_null()) return;
                if (!value.is_object()) {fail(path,"需要条件或效果对象");return;}
                for (const auto& [key, group] : value.object_items())
                {
                    const auto p = path + "." + key;
                    if (key=="use")
                    {
                        link(group,p,guard ? "conditions" : "effects");
                        if ((!guard && value.object_items().size()!=1) || path.rfind("conditions/",0)==0 || path.rfind("effects/",0)==0)
                            fail(p,"模板不能嵌套，效果引用不能与其他字段混用");
                        continue;
                    }
                    if (guard && (key=="all" || key=="any" || key=="not"))
                    {
                        if (key=="not")
                        {
                            if (!group.is_object()) fail(p,"需要一个条件");
                            else effects(group,p,true);
                        }
                        else
                        {
                            if (group.array_items().empty()) fail(p,"需要非空条件列表");
                            int i=0;
                            for (const auto& term:group.array_items())
                            {
                                if (!term.is_object()) fail(p,"条件需要对象");
                                else effects(term,p+"["+std::to_string(i++)+"]",true);
                            }
                        }
                        continue;
                    }
                    if (key=="weather") {link(group,p,"climate");continue;}
                    if (key=="state" && guard) {link(group,p,"states");continue;}
                    if (key=="time" && guard)
                    {
                        if (parseTime(group["start"].string_value(),true)<0 || parseTime(group["end"].string_value(),true)<0)
                            fail(p,"需要有效起止时间");
                        if (has(group,"date") && (has(group,"weekdays") || parseTime(group["date"].string_value()+" 00:00")<0))
                            fail(p,"日期无效或同时设置了日期和星期");
                        if (has(group,"weekdays") && group["weekdays"].array_items().empty()) fail(p,"至少选择一个星期");
                        for (const auto& d:group["weekdays"].array_items())
                            if (!integer(d,1) || d.number_value()>7) fail(p,"星期必须为 1 至 7");
                        continue;
                    }
                    if (key=="money")
                    {
                        if (!integer(group,guard?0:std::numeric_limits<int>::min())) fail(p,"金额无效");
                        continue;
                    }
                    if (key=="affection")
                    {
                        if (!group.is_object()) fail(p,"请指定人物与好感值");
                        for (const auto& [id,n]:group.object_items())
                        {
                            link(id,p,"profiles");
                            if (!integer(n,guard?0:-100) || n.number_value()>100) fail(p,"好感值越界");
                        }
                        continue;
                    }
                    if (key == "minutes" && !guard)
                    {
                        if (schedule || !integer(group))
                            fail(p, schedule ? "日程不能推进时间" : "分钟数应为非负整数");
                        continue;
                    }
                    if (key == "clues")
                    {
                        if (!group.is_array())
                            fail(p, "应为线索 ID 数组");
                        for (const auto& clue : group.array_items())
                            link(clue, p, "clues");
                        continue;
                    }
                    if (key != "flags" && key != "items" && key != "quests")
                    {
                        fail(p, guard ? "未知条件" : "未知效果");
                        continue;
                    }
                    if (!group.is_object())
                        fail(p, "应为对象");
                    for (const auto& [id, v] : group.object_items())
                    {
                        const auto location = p + "." + id;
                        if (key == "flags")
                        {
                            if (!identifier(id) || !v.is_bool())
                                fail(location, "标记应有非空 ID 和布尔值");
                            continue;
                        }
                        link(id, location, key);
                        if (key == "quests" && !status(v))
                            fail(location, "任务状态应为 active、completed 或 failed");
                        if (key == "items" && !integer(v, guard ? 0 : std::numeric_limits<int>::min()))
                            fail(location, guard ? "物品门槛应为非负整数" : "物品增减量应为整数");
                    }
                }
            }

            void action(const Json& value, const std::string& path, bool schedule = false)
            {
                if (has(value, "next"))
                    link(value["next"], path + ".next", "states");
                field(value, path + ".", "when", Json::OBJECT);
                field(value, path + ".", "effects", Json::OBJECT);
                effects(value["when"], path + ".when", true);
                effects(value["effects"], path + ".effects", false, schedule);
            }

            void speech(const Json& line, const std::string& path, const std::string& state)
            {
                if (!identifier(line["text"].string_value()))
                    fail(path + ".text", "请输入对话文本");
                if (has(line, "when"))
                    fail(path + ".when", "请将条件设置在选项上");
                action(line, path);
                field(line, path + ".", "choices", Json::ARRAY);
                const auto& choices = line["choices"].array_items();
                const auto& initial = root["states"][root["initial"].string_value()];
                const auto follow = [&](const Json& choice, const std::string& p) {
                    const auto& source = has(choice, "continue_with") ? choice : line;
                    if (!has(source, "continue_with"))
                        return;
                    const auto& speaker = source["continue_with"];
                    link(speaker, p + ".continue_with", "residents");
                    const auto& next = has(choice, "next") ? choice["next"] : line["next"];
                    const auto& target = next.is_string() ? next.string_value() : state;
                    if (!has(root["states"][target], speaker.string_value()) && !has(initial, speaker.string_value()))
                        fail(p + ".continue_with", "状态 " + target + " 中没有对应台词：" + speaker.dump());
                };
                if (choices.empty())
                    follow({}, path);
                for (std::size_t i = 0; i < choices.size(); ++i)
                {
                    const auto& choice = choices[i];
                    const auto p = path + ".choices[" + std::to_string(i) + "]";
                    if (!identifier(choice["text"].string_value()))
                        fail(p + ".text", "请输入选项文本");
                    action(choice, p);
                    follow(choice, p);
                }
            }

            static bool reserved(const std::string& id)
            {
                return id == "effects" || id == "events" || id == "objective" || id == "target" ||
                       id == "map_trigger" || id == "wait_nearby" || id == "timeline" || id == "$player";
            }

            void states()
            {
                if (!root["states"].is_object() || root["states"].object_items().empty())
                    fail("states", "请至少创建一个剧情状态");
                link(root["initial"], "initial", "states");
                for (const auto& [id, state] : root["states"].object_items())
                {
                    const auto path = "states." + id + ".";
                    if (!identifier(id) || !state.is_object())
                        fail("states." + id, "状态应有非空 ID，内容应为对象");
                    field(state, path, "objective", Json::STRING);
                    field(state, path, "map_trigger", Json::STRING);
                    field(state, path, "wait_nearby", Json::BOOL);
                    field(state, path, "events", Json::OBJECT);
                    field(state, path, "effects", Json::OBJECT);
                    if (has(state, "timeline"))
                        link(state["timeline"], path + "timeline", "timelines");
                    if (has(state, "target"))
                        link(state["target"], path + "target", "residents");
                    effects(state["effects"], path + "effects");
                    if (id == root["initial"].string_value())
                    {
                        const auto& entry = has(state["effects"],"use") ? root["effects"][state["effects"]["use"].string_value()] : state["effects"];
                        const auto money=root["world"]["money"].number_value()+entry["money"].number_value();
                        if (money<0 || money>std::numeric_limits<int>::max()) fail(path,"开局余额越界");
                        if (startTime(root) + entry["minutes"].number_value() >= endTime)
                            fail(path + "effects.minutes", "开局时间超出日历范围");
                        for (const auto& [item, delta] : entry["items"].object_items())
                            if (delta.number_value() < 0)
                                fail(path + "effects.items." + item, "开局背包为空，不能扣除物品");
                    }
                    for (const auto& [event, next] : state["events"].object_items())
                    {
                        if (!identifier(event))
                            fail(path + "events", "事件 ID 不能为空");
                        link(next, path + "events." + event, "states");
                    }
                    for (const auto& [name, value] : state.object_items())
                    {
                        if (reserved(name))
                            continue;
                        if (has(root["residents"], name))
                            speech(value, path + name, id);
                        else if (has(value, "text") || has(value, "choices") || has(value, "next"))
                            fail(path + name, "请先在 residents 中添加该说话人");
                    }
                }
            }

            void calendar()
            {
                field(root, "", "clock", Json::OBJECT);
                const auto& clock = root["clock"];
                if (has(clock, "start") && parseTime(clock["start"].string_value()) < 0)
                    fail("clock.start", "请输入有效日期时间 YYYY-MM-DD HH:MM");
                const auto& step = clock["seconds_per_minute"];
                if (has(clock, "seconds_per_minute") &&
                    (!step.is_number() || !std::isfinite(step.number_value()) || step.number_value() < 0))
                    fail("clock.seconds_per_minute", "请输入非负秒数，0 表示手动推进");
                field(root, "", "schedules", Json::ARRAY);
                std::set<std::string> ids;
                const auto& appointments = root["schedules"].array_items();
                for (std::size_t i = 0; i < appointments.size(); ++i)
                {
                    const auto& event = appointments[i];
                    const auto path = "schedules[" + std::to_string(i) + "]";
                    const auto& id = event["id"].string_value();
                    const auto& at = event["at"].string_value();
                    if (!identifier(id) || !ids.insert(id).second)
                        fail(path + ".id", "日程 ID 为空或重复：" + id);
                    if (parseTime(at, at.size() == 5) < 0)
                        fail(path + ".at", "请输入 YYYY-MM-DD HH:MM 或每日 HH:MM");
                    action(event, path, true);
                    const auto& next = event["next"].string_value();
                    if (has(root["states"][next]["effects"], "minutes"))
                        fail(path + ".next", "日程目标状态 " + next + " 不能包含 effects.minutes");
                }
            }

            void routines(const Json& resident, const std::string& path)
            {
                field(resident, path + ".", "routine", Json::ARRAY);
                std::set<std::string> ids;
                size_t index = 0;
                for (const auto& slot : resident["routine"].array_items())
                {
                    const auto p = path + ".routine[" + std::to_string(index++) + "].";
                    const auto& id = slot["id"].string_value();
                    if (!identifier(id) || !ids.insert(id).second) fail(p + "id", "时段 ID 为空或重复");
                    field(slot, p, "label", Json::STRING);
                    field(slot, p, "place", Json::STRING);
                    field(slot, p, "silent", Json::BOOL);
                    if (has(slot, "dialogue"))
                    {
                        if (slot["silent"].bool_value()) fail(p + "silent", "静默时段不能设置普通对话");
                        speech(slot["dialogue"], p + "dialogue", {});
                    }
                    if (has(slot, "special"))
                    {
                        const auto& special = slot["special"];
                        if (!identifier(special["text"].string_value())) fail(p + "special.text", "请填写特殊剧情台词");
                        if (has(special, "from")) link(special["from"], p + "special.from", "states");
                        if (!has(special, "next")) fail(p + "special.next", "请选择特殊剧情去向");
                        action(special, p + "special");
                        if (has(special, "choices") || has(special, "continue_with"))
                            fail(p + "special", "特殊剧情请在目标状态中编排后续对话");
                    }
                    for (auto key : {"start", "end"})
                        if (parseTime(slot[key].string_value(), true) < 0) fail(p + key, "时间格式为 HH:MM");
                    if (has(slot,"date") && (has(slot,"weekdays") || parseTime(slot["date"].string_value()+" 00:00") < 0))
                        fail(p + "date", "指定 YYYY-MM-DD 时不能再指定星期");
                    if (has(slot,"weekdays"))
                    {
                        std::set<int> days;
                        for (const auto& d : slot["weekdays"].array_items())
                            if (!integer(d,1) || d.int_value()>7 || !days.insert(d.int_value()).second)
                                fail(p + "weekdays", "星期用 1 到 7 表示，不可重复");
                        if (days.empty()) fail(p + "weekdays", "至少选择一天，或删除此字段表示每天");
                    }
                    field(slot,p,"when",Json::OBJECT);
                    effects(slot["when"],p+"when",true);
                    const auto& mode = slot["behavior"].string_value();
                    if (mode != "stay" && mode != "wander" && mode != "home" && mode != "goto" && mode != "patrol" && mode != "sequence")
                        fail(p + "behavior", "未知行为");
                    for (auto key : {"speed","pause"})
                    {
                        field(slot,p,key,Json::NUMBER);
                        const double v = slot[key].number_value();
                        if (v<0 || v>std::numeric_limits<float>::max()) fail(p+key,"应为非负有限数值");
                    }
                    if (mode!="stay" && has(slot,"speed") && slot["speed"].number_value()<=0)
                        fail(p+"speed","移动速度应大于零");
                    field(slot,p,"points",Json::ARRAY);
                    const auto& points = slot["points"].array_items();
                    if ((mode=="goto" && points.size()!=1) || (mode=="patrol" && points.size()<2))
                        fail(p+"points","前往需一个路点，巡逻至少两个");
                    for (const auto& point : points)
                    {
                        for (auto key : {"speed","pause"})
                            if (has(point,key) && (!point[key].is_number() || point[key].number_value()<0 ||
                                point[key].number_value()>std::numeric_limits<float>::max() ||
                                (std::string_view(key)=="speed" && point[key].number_value()==0)))
                                fail(p+"points","路点速度须大于零，停留时间不能为负");
                        for (auto axis : {"x","y"})
                            if (!point[axis].is_number() || std::abs(point[axis].number_value())>1e7)
                                fail(p+"points",std::string("请填写路点坐标 ")+axis);
                    }
                }
            }

            void world()
            {
                validateLifeAssets(root,errors);
                for (const auto* key:{"world","goods","shops","conditions","effects","rules"}) field(root,"",key,Json::OBJECT);
                const auto& w=root["world"];
                if (has(w,"weather")) link(w["weather"],"world.weather","climate");
                else if (has(root,"climate") && !has(root["climate"],"clear")) fail("world.weather","请选择开局天气");
                if (has(w,"money") && !integer(w["money"])) fail("world.money","余额无效");
                const auto morning=has(w,"sunrise") ? w["sunrise"].number_value() : 6.;
                const auto evening=has(w,"sunset") ? w["sunset"].number_value() : 18.5;
                for (const auto* key:{"sunrise","sunset"}) field(w,"world.",key,Json::NUMBER);
                if (!(morning>=0 && morning<evening && evening<24)) fail("world","日出日落时间无效");
                for (const auto& [id,v]:root["profiles"].object_items())
                    if (has(v,"affection") && (!integer(v["affection"]) || v["affection"].number_value()>100)) fail(id,"好感值无效");
                for (const auto& [id,v]:root["goods"].object_items())
                {
                    link(id,"goods/"+id,"items");
                    if (!integer(v["price"]) || !identifier(v["label"].string_value())) fail("goods/"+id,"商品价格或名称无效");
                }
                for (const auto& [id,v]:root["shops"].object_items())
                {
                    const auto at="shops/"+id;
                    link(v["location"],at,"locations");
                    if (!identifier(id) || !identifier(v["label"].string_value()) || v["stock"].object_items().empty() ||
                        parseTime(v["open"].string_value(),true)<0 || parseTime(v["close"].string_value(),true)<0) fail(at,"营业时间、名称或库存无效");
                    effects(v["when"],at+".when",true);
                    for (const auto& [item,n]:v["stock"].object_items())
                    {
                        link(item,at,"goods");
                        if (!integer(n)) fail(at,"库存无效");
                    }
                }
                for (const auto* table:{"conditions","effects"})
                    for (const auto& [id,v]:root[table].object_items())
                    {
                        if (!identifier(id) || !v.is_object()) fail(id,"模板无效");
                        effects(v,std::string(table)+"/"+id,std::string_view(table)=="conditions",true);
                    }
                for (const auto& [id,v]:root["rules"].object_items())
                {
                    const auto at="rules/"+id;
                    const auto& type=v["trigger"];
                    const auto& target=v["target"].string_value();
                    if (!identifier(id) || !identifier(target)) fail(at,"需要事件 ID 和目标");
                    if (type=="time")
                    {
                        if (parseTime(target,target.size()==5)<0 || has(root["states"][v["next"].string_value()]["effects"],"minutes"))
                            fail(at,"时间无效或目标状态推进了时间");
                    }
                    else if (type=="talk") link(target,at,"residents");
                    else if (type=="buy") link(target,at,"goods");
                    else if (type=="enter") link(target,at,"locations");
                    else if (type!="inspect" && type!="script") fail(at,"触发类型无效");
                    if (has(v,"once") && v["once"]!="ever" && v["once"]!="day" && v["once"]!="always") fail(at,"触发频率无效");
                    action(v,at,type=="time");
                }
            }

            void run()
            {
                field(root, "", "minimap", Json::STRING);
                field(root, "", "chatter", Json::ARRAY);
                size_t index = 0;
                for (const auto& chat : root["chatter"].array_items())
                {
                    const auto path = "chatter[" + std::to_string(index++) + "].";
                    link(chat["a"], path+"a", "residents");
                    link(chat["b"], path+"b", "residents");
                    if (chat["a"] == chat["b"]) fail(path+"b", "请选择两位不同的居民");
                    const auto& lines = chat["lines"].array_items();
                    if (lines.size() < 2) fail(path+"lines", "至少需要两句对话");
                    for (const auto& line : lines)
                        if (!identifier(line.string_value())) fail(path+"lines", "请填写非空对话");
                }
                field(root, "", "residents", Json::OBJECT);
                for (const auto& [id, resident] : root["residents"].object_items())
                {
                    const auto path = "residents." + id;
                    if (!identifier(id) || reserved(id) || !resident.is_object())
                        fail(path, "居民应为对象，ID 不能为空或与状态字段同名");
                    field(resident, path + ".", "label", Json::STRING);
                    routines(resident, path);
                    for (const auto* key : {"speed", "range", "wait", "width", "center_y"})
                    {
                        field(resident, path + ".", key, Json::NUMBER);
                        const auto number = resident[key].number_value();
                        if (!std::isfinite(number) || (std::string_view(key) != "center_y" && number < 0))
                            fail(path + "." + key, "请填写有效数值，速度、范围和等待时间不能为负");
                    }
                }
                for (const auto* key : {"items", "quests", "clues"})
                {
                    field(root, "", key, Json::OBJECT);
                    for (const auto& [id, label] : root[key].object_items())
                        if (!identifier(id) || !identifier(label.string_value()))
                            fail(std::string(key) + "." + id, "请输入非空 ID 和显示名称");
                }
                world();
                states();
                calendar();
            }
        };
    } // namespace

    std::vector<std::string> StoryRuntime::validate(const Json& definition)
    {
        Validator validator {definition, {}};
        validator.run();
        for (auto& issue : StoryTimeline::validate(definition))
            validator.errors.push_back(std::move(issue));
        return std::move(validator.errors);
    }
} // namespace Piccolo
