#include "runtime/function/story/story_asset.h"
#include "runtime/function/story/story_detail.h"
#include "runtime/function/global/global_context.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/data_table/table_assets.h"

#include <algorithm>
#include <fstream>
#include <set>

namespace Piccolo
{
    namespace fs = std::filesystem;
    namespace
    {
        bool readFile(const fs::path& path, Json& data, std::string& error)
        {
            std::ifstream input(path, std::ios::binary);
            if (!input)
            {
                error = "无法读取剧情资源：" + path.generic_string();
                return false;
            }
            data = Json::parse(std::string(std::istreambuf_iterator<char>(input), {}), error);
            if (!error.empty()) error = path.generic_string() + "：" + error;
            return error.empty();
        }

        bool relativeJson(const std::string& file)
        {
            const fs::path path(file);
            return path.extension() == ".json" && !path.has_root_path() && file.find('\0') == std::string::npos &&
                   file.find('\\') == std::string::npos && path == path.lexically_normal() && *path.begin() != "..";
        }

        fs::file_time_type stamp(const fs::path& path)
        {
            std::error_code ec;
            return fs::last_write_time(path, ec);
        }
    }

    bool readStorySections(const fs::path& entry, const StoryReader& read, Json& definition,
                           std::string& error, Json* sections)
    {
        Json main;
        error.clear();
        if (!read(entry, main, error)) return false;
        if (!main.is_object() || (StoryDetail::has(main,"sections") && !main["sections"].is_object()))
        {
            error = "剧情入口或 sections 不是对象：" + entry.generic_string();
            return false;
        }
        auto root = main.object_items();
        root.erase("sections");
        std::set<fs::path> files {entry};
        for (const auto& [key, ref] : main["sections"].object_items())
        {
            const auto& file = ref.string_value();
            const auto path = entry.parent_path()/file;
            if (!StoryDetail::identifier(key) || key == "sections" || root.count(key) || !relativeJson(file) ||
                !files.insert(path).second)
            {
                error = "分卷冲突或路径无效：sections." + key + " " + file;
                return false;
            }
            if (!read(path, root[key], error)) return false;
        }
        if (sections) *sections = main["sections"];
        definition = std::move(root);
        return true;
    }

    void checkStoryFiles(const Json& definition, std::vector<std::string>& errors)
    {
        const auto& assets = g_runtime_global_context.m_asset_manager;
        const auto require = [&](const std::string& name, const std::string& url) {
            std::error_code ec;
            if (!relativeJson(url) || !fs::is_regular_file(assets->getFullPath(url),ec))
                errors.push_back(name+"：资源文件不存在 "+url);
        };
        validateTableAssets(definition, errors);
        for (const auto& [id,clip] : definition["gestures"].object_items()) require("gestures/"+id,clip.string_value());
        if (definition["minimap"].is_string()) require("minimap",definition["minimap"].string_value());
    }

    bool loadStoryAsset(const std::string& url, Json& definition, std::string& error)
    {
        const auto path = g_runtime_global_context.m_asset_manager->getFullPath(url);
        Json draft;
        if (!readStorySections(path,readFile,draft,error)) return false;
        std::vector<std::string> errors;
        checkStoryFiles(draft,errors);
        if (!errors.empty()) {error=errors.front(); return false;}
        definition=std::move(draft);
        return true;
    }

    void StoryWatch::bind(const std::string& url)
    {
        m_files.clear();
        const auto entry = g_runtime_global_context.m_asset_manager->getFullPath(url);
        m_files.push_back({entry,stamp(entry)});
        Json main;
        std::string error;
        if (!readFile(entry,main,error)) return;
        for (const auto& [_, ref] : main["sections"].object_items())
            if (relativeJson(ref.string_value()))
            {
                const auto path = entry.parent_path()/ref.string_value();
                m_files.push_back({path,stamp(path)});
            }
    }

    bool StoryWatch::changed()
    {
        for (const auto& file : m_files)
            if (file.time != stamp(file.path)) return true;
        return false;
    }

    std::vector<StoryReference> storyReferences(const Json& root)
    {
        std::vector<StoryReference> refs;
        const auto link = [&](const std::string& at, const std::string& table, const Json& id) {
            if (id.is_string() && !id.string_value().empty()) refs.push_back({at,table+"/"+id.string_value()});
        };
        for (const auto& [table, spec] : root["schema"].object_items())
            for (const auto& field : spec["fields"].array_items())
                if (field["type"]=="ref")
                    for (const auto& [id, item] : root[table].object_items())
                    {
                        const auto& key=field["key"].string_value();
                        link(table+"/"+id+"."+key,field["table"].string_value(),item[key]);
                    }
        for (const auto& [id, profile] : root["profiles"].object_items())
        {
            link("profiles/"+id+".appearance", "people", profile["appearance"]);
            link("profiles/"+id+".home", "locations", profile["home"]);
        }
        for (const auto& [id, loc] : root["locations"].object_items())
            for (const auto& point : loc["links"].array_items()) link("locations/"+id+".links", "locations", point);
        for (const auto& [id, behavior] : root["behaviors"].object_items())
            for (const auto& step : behavior["steps"].array_items())
            {
                if (step["target"] != "$location") link("behaviors/"+id+".target", "locations", step["target"]);
                link("behaviors/"+id+".clip", "gestures", step["clip"]);
            }
        for (const auto& [id, person] : root["residents"].object_items())
            for (const auto& entry : person["routine"].array_items())
            {
                const auto at = "residents/"+id+"."+entry["id"].string_value();
                link(at, "locations", entry["location"]);
                link(at, "behaviors", entry["sequence"]);
            }
        for (const auto& [id, shop] : root["shops"].object_items())
        {
            link("shops/"+id, "locations", shop["location"]);
            for (const auto& [item, _] : shop["stock"].object_items()) link("shops/"+id, "goods", item);
        }
        const auto visit = [&](const auto& self, const Json& node, const std::string& path) -> void {
            for (const auto& [key, value] : node.object_items())
            {
                const auto here = path+"."+key;
                if (key=="next" || key=="from") link(here,"states",value);
                if (key=="timeline") link(here,"timelines",value);
                if (key=="use") link(here,path.find(".effects")!=std::string::npos?"effects":"conditions",value);
                if (key=="weather") link(here,"climate",value);
                if (key=="target" && node["trigger"]=="enter") link(here,"locations",value);
                if (key=="target" && node["trigger"]=="buy") link(here,"goods",value);
                if (key=="events") for (const auto& [event, state] : value.object_items()) link(here+"."+event,"states",state);
                if (key=="quests" || key=="items" || key=="affection")
                    for (const auto& [id, _] : value.object_items()) link(here,key=="affection" ? "profiles" : key,id);
                if (key=="clues") for (const auto& id : value.array_items()) link(here,"clues",id);
                if ((key=="actor" || key=="speaker" || key=="continue_with" || key=="target") && value!="$player" &&
                    value.is_string() && root["residents"].object_items().count(value.string_value())) link(here,"residents",value);
                if (root["residents"].object_items().count(key) && value["text"].is_string()) link(here,"residents",key);
                if (value.is_object() || value.is_array()) self(self,value,here);
            }
            int i=0;
            for (const auto& item : node.array_items()) self(self,item,path+"["+std::to_string(i++)+"]");
        };
        for (const auto* table : {"states","residents","rules","timelines","conditions","effects"})
            for (const auto& [id, value] : root[table].object_items()) visit(visit,value,std::string(table)+"/"+id);
        visit(visit,root["schedules"],"schedules");
        std::sort(refs.begin(),refs.end(),[](const auto& a,const auto& b){
            return a.source==b.source ? a.target<b.target : a.source<b.source;
        });
        refs.erase(std::unique(refs.begin(),refs.end(),[](const auto& a,const auto& b){
            return a.source==b.source && a.target==b.target;
        }),refs.end());
        return refs;
    }

    void validateLifeAssets(const Json& root, std::vector<std::string>& errors)
    {
        using namespace StoryDetail;
        validateStorySchema(root,errors);
        const auto fail = [&](const std::string& path, const std::string& reason) { errors.push_back(path+"："+reason); };
        for (const auto* key : {"ui","climate"})
            if (has(root,key) && !root[key].is_object()) fail(key,"应为配置表");
        const auto& ui = root["ui"];
        for (const auto* key : {"colors","widths","text"})
            if (has(ui,key) && !ui[key].is_object()) fail(std::string("ui.")+key,"应为配置表");
        for (const auto& [key,c] : ui["colors"].object_items())
            if (c.array_items().size()!=4 || !std::all_of(c.array_items().begin(),c.array_items().end(),[](const Json& n){
                    return integer(n) && n.int_value()<=255;
                })) fail("ui.colors."+key,"应为 RGBA 四个 0 到 255 的整数");
        for (const auto& [key,n] : ui["widths"].object_items())
            if (!integer(n,200) || n.int_value()>4096) fail("ui.widths."+key,"窗口宽度应在 200 到 4096 之间");
        for (const auto& [key,s] : ui["text"].object_items())
            if (!s.is_string()) fail("ui.text."+key,"请输入文字");
        if (has(ui,"journal") && !ui["journal"].is_array()) fail("ui.journal","应为手册模块列表");
        std::set<std::string> blocks;
        for (const auto& block : ui["journal"].array_items())
            if ((block!="items" && block!="relationships" && block!="clues" && block!="quests") ||
                !blocks.insert(block.string_value()).second) fail("ui.journal","未知或重复的手册模块");
        for (const auto& [id,sky] : root["climate"].object_items())
        {
            if (!identifier(id) || !identifier(sky["label"].string_value())) fail("climate/"+id,"缺少天气名称");
            for (const auto* field : {"sunlight","mist"})
                if (!sky[field].is_number() || !(sky[field].number_value()>=0 && sky[field].number_value()<=10))
                    fail("climate/"+id+"."+field,"系数应在 0 到 10 之间");
        }
        for (const auto* key : {"locations","profiles","behaviors","gestures"})
        {
            if (has(root,key) && !root[key].is_object()) fail(key,"应为 ID 表");
            for (const auto& [id, data] : root[key].object_items())
            {
                const auto at = std::string(key)+"/"+id;
                if (!identifier(id) || id.find('/') != std::string::npos || id.front()=='$') fail(at,"ID 无效");
                if (std::string_view(key)=="gestures")
                {
                    if (!relativeJson(data.string_value())) fail(at,"动作文件无效");
                }
                else if (!data.is_object() || !identifier(data["label"].string_value())) fail(at,"请填写名称");
            }
        }
        for (const auto& [id, profile] : root["profiles"].object_items())
        {
            const auto at = "profiles/"+id;
            const auto& look = profile["appearance"].string_value();
            if (!identifier(look) || look.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")!=std::string::npos)
                fail(at,"外观 ID 无效");
            if (has(profile,"home") && !profile["home"].is_string()) fail(at,"住所应为地点 ID");
        }
        for (const auto& [id, loc] : root["locations"].object_items())
        {
            const auto at = "locations/"+id;
            const auto& pos = loc["position"].array_items();
            if (pos.size()!=3 || !std::all_of(pos.begin(),pos.end(),[](const Json& n){return n.is_number() && std::abs(n.number_value())<=1.e7;}))
                fail(at,"地点需要三个有效坐标");
            if (has(loc,"capacity") && !integer(loc["capacity"],1)) fail(at,"容量应为正整数");
            if (has(loc,"links") && !loc["links"].is_array()) fail(at,"连接应为地点列表");
            std::set<std::string> seen;
            for (const auto& dest : loc["links"].array_items())
                if (!identifier(dest.string_value()) || dest==id || !seen.insert(dest.string_value()).second)
                    fail(at,"连接无效、重复或指向自身");
        }
        for (const auto& [id, behavior] : root["behaviors"].object_items())
        {
            const auto at = "behaviors/"+id;
            const auto& steps = behavior["steps"].array_items();
            if (steps.empty() || steps.size()>256) fail(at,"需要 1 至 256 个步骤");
            if (has(behavior,"repeat") && !behavior["repeat"].is_bool()) fail(at,"循环应为布尔值");
            int index=0;
            for (const auto& step : steps)
            {
                const auto where = at+".steps["+std::to_string(index++)+"]";
                const auto& op = step["op"].string_value();
                if (op=="move" || op=="face")
                {
                    if (!identifier(step["target"].string_value())) fail(where,"请选择目标地点");
                }
                else if (op=="wait" || op=="say" || op=="action")
                {
                    const double length = step["seconds"].number_value();
                    if (!(length>0 && length<=86400)) fail(where,"请设置 0 至 86400 秒内的正时长");
                    if (op=="say" && !identifier(step["text"].string_value())) fail(where,"缺少台词");
                    if (op=="action" && !identifier(step["clip"].string_value())) fail(where,"请选择动作");
                }
                else fail(where,"未知行为指令");
            }
        }
        for (const auto& [id, person] : root["residents"].object_items())
            for (const auto& slot : person["routine"].array_items())
                if (slot["behavior"]=="sequence" && (!identifier(slot["location"].string_value()) || !identifier(slot["sequence"].string_value())))
                    fail("residents/"+id+"."+slot["id"].string_value(),"请选择地点和行为序列");
        for (const auto& ref : storyReferences(root))
        {
            const auto slash = ref.target.find('/');
            const auto table = ref.target.substr(0,slash);
            if ((table=="locations" || table=="behaviors" || table=="gestures") && !has(root[table],ref.target.substr(slash+1)))
                fail(ref.source,"引用不存在："+ref.target);
        }
    }
}
