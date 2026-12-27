#include "game_text.h"
#include "game_controls.h"
#include "runtime/function/global/global_context.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include <cstdlib>
#include <map>
#include <stdexcept>

namespace Narusaka::Text
{
    namespace
    {
        using Table=std::map<std::string,std::string,std::less<>>;
        struct Catalog { Table messages,keys; } base,translated;
        std::string current;
        bool load(const std::string& language,Catalog& result)
        {
            const auto& assets=*Piccolo::g_runtime_global_context.m_asset_manager;
            const auto path="asset/locales/"+language+".json";
            Json data;
            if (!std::filesystem::is_regular_file(assets.getFullPath(path)) || !assets.loadJson(path,data) ||
                !data["messages"].is_object()) return false;
            auto fill=[](Table& table,const Json& entries) {
                for (const auto& [id,v]:entries.object_items())
                    if (v.is_string() && !v.string_value().empty()) table.emplace(id,v.string_value());
            };
            fill(result.messages,data["messages"]);
            fill(result.keys,data["keys"]);
            return !result.messages.empty();
        }
    }
    void initialize()
    {
        if (!current.empty()) return;
        if (!load("zh-CN",base)) throw std::runtime_error("Missing or invalid asset/locales/zh-CN.json");
        const char* value=std::getenv("NARUSAKA_LANG");
        setLocale(value?value:"zh-CN");
    }
    bool setLocale(std::string language)
    {
        if (base.messages.empty() && !load("zh-CN",base)) return false;
        if (language=="zh") language="zh-CN";
        if (language==current && !current.empty()) return true;
        Catalog next;
        bool found=language=="zh-CN";
        if (!found && !language.empty() && language.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-")==std::string::npos)
        {
            found=load(language,next);
            const auto dash=language.find('-');
            if (!found && dash!=std::string::npos) { language.resize(dash); found=load(language,next); }
        }
        translated=std::move(next);
        current=found?language:"zh-CN";
        return found;
    }
    std::string_view locale() {return current;}
    std::string_view lookup(std::string_view id,std::string_view fallback)
    {
        for (const auto* catalog:{&translated,&base})
            if (auto it=catalog->messages.find(id);it!=catalog->messages.end()) return it->second;
        return fallback.empty()?id:fallback;
    }
    std::string_view key(std::string_view name)
    {
        if (auto it=translated.keys.find(name);it!=translated.keys.end()) return it->second;
        return name;
    }
    std::string get(std::string_view id,Args args) {return Controls::hints(lookup(id),args);}
}
