#pragma once
#include "ui_tree.h"
#include <algorithm>
#include <cmath>

namespace Piccolo::UI
{
    struct Frame
    {
        Vector2 translation;
        float scale {1}, opacity {1};
        UIColor tint {0xffffffff};
        UIColor apply(UIColor c) const
        {
            if (opacity == 1 && tint == 0xffffffff) return c;
            auto channel = [&](int shift) { return ((c >> shift) & 255) * ((tint >> shift) & 255) / 255; };
            return rgba(channel(0),channel(8),channel(16),uint8_t(channel(24)*opacity));
        }
    };

    inline float ease(const std::string& curve, float t)
    {
        const float u = 1-t;
        if (curve == "in") return t*t;
        if (curve == "out") return 1-u*u;
        if (curve == "inOut") return t*t*(3-2*t);
        if (curve == "back") return 1 + u*u*(1.70158f-2.70158f*u);
        if (curve == "bounce")
        {
            if (t < 1/2.75f) return 7.5625f*t*t;
            if (t < 2/2.75f) { t -= 1.5f/2.75f; return 7.5625f*t*t+.75f; }
            if (t < 2.5f/2.75f) { t -= 2.25f/2.75f; return 7.5625f*t*t+.9375f; }
            t -= 2.625f/2.75f;
            return 7.5625f*t*t+.984375f;
        }
        return t;
    }

    inline Frame sample(const Json::array& frames, float time, const Json& props, bool repeat = true)
    {
        if (frames.empty()) return {};
        const float duration = number(frames.back()["time"]);
        time = std::max(0.f,time-number(props["delay"]));
        if (repeat && duration > 0 && flag(props["loop"],false))
            time = std::fmod(time,duration*(flag(props["pingPong"],false) ? 2 : 1));
        if (repeat && flag(props["pingPong"],false) && time > duration) time = std::max(0.f,2*duration-time);
        if (flag(props["reverse"],false)) time = std::max(0.f,duration-time);
        auto it = std::lower_bound(frames.begin(),frames.end(),time,[](const Json& k,float t){ return number(k["time"]) < t; });
        if (it == frames.end()) --it;
        const auto& a = it == frames.begin() ? *it : *(it-1);
        const auto& b = *it;
        const float start = number(a["time"]), span = number(b["time"]) - start;
        const float t = span > 0 ? ease(b["ease"].string_value(),std::clamp((time-start)/span,0.f,1.f)) : 0;
        auto lerp = [&](float x,float y){ return x+(y-x)*t; };
        auto prop = [&](const char* key,float fallback){ return lerp(number(a[key],fallback),number(b[key],fallback)); };
        const auto from = color(a["color"],0xffffffff), to = color(b["color"],0xffffffff);
        auto channel = [&](int shift){ return uint8_t(std::clamp(lerp((from>>shift)&255,(to>>shift)&255),0.f,255.f)); };
        return {{prop("x",0),prop("y",0)},std::max(.001f,prop("scale",1)),std::clamp(prop("opacity",1),0.f,1.f),
                rgba(channel(0),channel(8),channel(16),channel(24))};
    }
}
