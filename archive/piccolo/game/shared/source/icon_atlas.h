#pragma once
#include "runtime/function/ui/ui_document.h"
#include <charconv>
#include <fstream>
#include <map>
#include <vector>

namespace Narusaka
{
    class IconAtlas
    {
        struct Span {unsigned char x,y,end; Piccolo::UIColor color;};
        std::map<std::string,std::vector<Span>> images;
        int size{};
    public:
        explicit IconAtlas(const std::filesystem::path& path)
        {
            std::ifstream file(path);
            std::string error;
            const auto data=Json::parse(std::string(std::istreambuf_iterator<char>(file),{}),error);
            size=data["size"].int_value();
            if (size<=0 || size>255) return;
            for (const auto& [key,value]:data["icons"].object_items())
            {
                const auto& hex=value.string_value();
                if (hex.empty() || hex.size()%12) continue;
                std::vector<Span> spans;
                spans.reserve(hex.size()/12);
                for (size_t i=0;i<hex.size();i+=12)
                {
                    unsigned char b[6];
                    for (int j=0;j<6;++j)
                    {
                        auto p=hex.data()+i+2*j;
                        if (std::from_chars(p,p+2,b[j],16).ptr!=p+2) return;
                    }
                    if (b[0]>=b[2] || b[2]>size || b[1]>=size) return;
                    spans.push_back({b[0],b[1],b[2],Piccolo::rgba(b[3],b[4],b[5])});
                }
                images.emplace(key,std::move(spans));
            }
        }
        bool contains(const std::string& key) const {return images.count(key)!=0;}
        void draw(Piccolo::GameCanvas& canvas,const std::string& key,Piccolo::Vector2 origin,float width) const
        {
            const float unit=width/size;
            for (auto run:images.at(key))
                canvas.fill(origin+Piccolo::Vector2(run.x,run.y)*unit,origin+Piccolo::Vector2(run.end,run.y+1)*unit,run.color);
        }
    };
}
