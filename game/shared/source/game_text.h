#pragma once
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>

namespace Narusaka::Text
{
    using Args = std::initializer_list<std::pair<std::string_view,std::string_view>>;
    void initialize();
    bool setLocale(std::string locale);
    std::string_view locale();
    std::string_view key(std::string_view name);
    std::string_view lookup(std::string_view id, std::string_view fallback={});
    std::string get(std::string_view id, Args args={});
}
