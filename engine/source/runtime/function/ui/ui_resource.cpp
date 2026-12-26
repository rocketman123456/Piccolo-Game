#include "ui_resource.h"
#include <algorithm>
#include <fstream>
#include <set>
#include <stdexcept>

namespace Piccolo::UI
{
    namespace
    {
        using Path = Resources::Path;
        auto stamp(const Path& path)
        {
            std::error_code ec;
            return std::filesystem::last_write_time(path, ec);
        }

        struct Compiler
        {
            Resources& output;
            std::map<Path, Json> cache;
            std::set<Path> expanding;

            const Json& read(const Path& path)
            {
                auto [it, added] = cache.try_emplace(path);
                if (!added) return it->second;
                output.files[path] = stamp(path);
                std::ifstream in(path, std::ios::binary);
                if (!in) throw std::runtime_error("无法打开 UI 资源: " + path.string());
                std::string error;
                it->second = Json::parse(std::string(std::istreambuf_iterator<char>(in), {}), error);
                if (!it->second.is_object()) throw std::runtime_error(path.string() + ": 需要 JSON 对象 " + error);
                return it->second;
            }

            static void merge(Json::object& dest, const Json& src, const Path& dir)
            {
                for (const auto& [key, value] : src.object_items())
                {
                    if (key == "children" || key == "theme" || key == "template") continue;
                    const auto& name = value.string_value();
                    if ((key == "image" || key == "font") && !name.empty() && name.front() != '$' && name.front() != '@')
                        dest[key] = (dir / name).lexically_normal().string();
                    else dest[key] = value;
                }
            }

            Json node(const Json& src, const Path& dir, Json theme, Path themeDir, int depth)
            {
                if (!src.is_object() || depth > 64) throw std::runtime_error("UI 控件无效或嵌套过深");
                if (src["theme"].is_string())
                {
                    const auto file = (dir / src["theme"].string_value()).lexically_normal();
                    theme = read(file);
                    themeDir = file.parent_path();
                }
                Json::object obj;
                const auto& prefab = src["template"].string_value();
                if (!prefab.empty())
                {
                    const auto file = (dir / prefab).lexically_normal();
                    if (!expanding.insert(file).second) throw std::runtime_error("循环 UI 模板: " + file.string());
                    auto base = node(read(file), file.parent_path(), theme, themeDir, depth + 1);
                    expanding.erase(file);
                    if (src["type"].string_value() == "List") obj["row"] = base;
                    else { obj = base.object_items(); obj["scoped"] = true; }
                }
                const auto& style = src["style"].string_value();
                if (!style.empty())
                {
                    if (!theme[style].is_object()) throw std::runtime_error("未定义 UI 样式: " + style);
                    merge(obj, theme[style], themeDir);
                }
                merge(obj, src, dir);
                for (auto& [k,v] : obj) if (const auto& s = v.string_value(); !s.empty() && s.front()=='@')
                {
                    const auto& variable = theme["variables"][s.substr(1)];
                    if (variable.is_null()) throw std::runtime_error("未知主题变量: "+s);
                    v = variable;
                }
                for (const auto* key : {"image","font"})
                {
                    auto it=obj.find(key);
                    if (it==obj.end()) continue;
                    const auto& name=it->second.string_value();
                    if (name.empty() || name.front()=='$') continue;
                    const auto path=(dir/name).lexically_normal();
                    if (!std::filesystem::is_regular_file(path)) throw std::runtime_error("UI 资源不存在: "+path.string());
                    it->second=path.string();
                }
                const auto kind = obj["type"].string_value();
                static const std::set<std::string> inputs {"Checkbox","Toggle","Slider","Stepper","Dropdown","Radio","Tabs"};
                if (inputs.count(kind)) { obj["control"]=kind; obj["type"]="Button"; }
                if (kind=="Dialog" || kind=="ContextMenu") obj["type"]="Popup";
                if (kind=="Tooltip" || kind=="Toast") { obj["type"]="Text"; obj["pointerOnly"]=true; }
                if (kind=="Tree" || kind=="Table") { obj["type"]="List"; obj["control"]=kind; }
                if (kind=="PageView") { obj["type"]="Panel"; obj["control"]=kind; }
                if (kind=="RichText")
                {
                    obj["type"]="Panel"; obj["layout"]="horizontal";
                    Json::array runs;
                    for (const auto& span : obj["spans"].array_items())
                    {
                        auto run = span.object_items();
                        if (span.is_string()) run["text"]=span;
                        run["type"]="Text"; run["width"]="auto";
                        for (const auto* k : {"font","fontSize","color"}) if (obj.count(k)) run.try_emplace(k,obj[k]);
                        runs.push_back(node(run,dir,theme,themeDir,depth+1));
                    }
                    obj["children"]=std::move(runs);
                }
                if (obj["virtual"].bool_value() && (obj["rowHeight"].number_value()<=0 || obj["spacing"].number_value()<0 || !obj.count("height")))
                    throw std::runtime_error("虚拟列表需要高度、正行高和非负间距");
                static const std::set<std::string> types {"Panel","Text","Button","Input","Progress","Image","Scroll","List","Popup","Custom","Spacer"};
                if (!types.count(obj["type"].string_value())) throw std::runtime_error("未知 UI 控件: " + obj["type"].dump());
                if (!src["row"].is_null())
                {
                    if (!src["row"].is_object()) throw std::runtime_error("列表行必须是控件对象");
                    auto row = src["row"].object_items();
                    if (!row.count("template")) row.try_emplace("type", "Button");
                    obj["row"] = node(row, dir, theme, themeDir, depth + 1);
                }
                if (!src["children"].is_null())
                {
                    if (!src["children"].is_array()) throw std::runtime_error("children 必须是数组");
                    Json::array children;
                    for (const auto& child : src["children"].array_items())
                        children.push_back(node(child, dir, theme, themeDir, depth + 1));
                    obj["children"] = std::move(children);
                }
                if (!src["animations"].is_null() && !src["animations"].is_object())
                    throw std::runtime_error("animations 必须是对象");
                for (const auto& [name, keys] : src["animations"].object_items())
                {
                    if (!keys.is_array()) throw std::runtime_error("动画关键帧必须是数组: " + name);
                    double previous = -1;
                    for (const auto& frame : keys.array_items())
                    {
                        const auto& time = frame["time"];
                        if (!time.is_number() || time.number_value() < 0 || time.number_value() <= previous)
                            throw std::runtime_error("动画时间必须非负且递增: " + name);
                        previous = time.number_value();
                        static const std::set<std::string> easing {"","linear","in","out","inOut","back","bounce"};
                        if (!easing.count(frame["ease"].string_value())) throw std::runtime_error("未知缓动曲线: "+name);
                    }
                }
                return obj;
            }
        };
    }

    static void validate(const Json& n,std::set<std::string>& ids,const std::string& prefix)
    {
        const auto& id = n["id"].string_value();
        if (!id.empty() && !ids.insert(prefix+id).second) throw std::runtime_error("重复 UI id: "+prefix+id);
        const auto scope = n["scoped"].bool_value() ? prefix+id+"." : prefix;
        for (const auto& child : n["children"].array_items()) validate(child,ids,scope);
        if (n["row"].is_object()) { std::set<std::string> local; validate(n["row"],local,{}); }
    }

    bool Resources::changed() const
    {
        return std::any_of(files.begin(), files.end(), [](const auto& entry) { return stamp(entry.first) != entry.second; });
    }

    void Resources::compile(const Json* source, const Path& file)
    {
        const auto path = file.empty() ? file : std::filesystem::absolute(file).lexically_normal();
        Compiler compiler {*this, {}, {path}};
        root = compiler.node(source ? *source : compiler.read(path), path.parent_path(), {}, {}, 0);
        std::set<std::string> ids;
        validate(root,ids,{});
    }
}
