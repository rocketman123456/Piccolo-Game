#include "ui_text.h"
#include <imgui_internal.h>
#include <algorithm>
#include <cmath>

namespace Piccolo::UI
{
    namespace
    {
        size_t advance(std::string_view s,size_t i,int direction)
        {
            do
            {
                if (direction > 0 ? i == s.size() : !i) break;
                i = direction > 0 ? i+1 : i-1;
            } while (i < s.size() && (s[i]&0xc0)==0x80);
            return i;
        }
        size_t lineStart(std::string_view s,size_t i) { return i ? s.rfind('\n',i-1)+1 : 0; }
        size_t lineEnd(std::string_view s,size_t i) { return std::min(s.size(),s.find('\n',i)); }
        Vector2 offset(GameCanvas& canvas,std::string_view s,size_t i,float size)
        {
            const size_t begin = lineStart(s,i);
            return {canvas.measure(s.substr(begin,i-begin),0,size).x,size*std::count(s.begin(),s.begin()+begin,'\n')};
        }
        size_t locate(GameCanvas& canvas,std::string_view s,Vector2 point,float size)
        {
            size_t i = 0;
            for (float y = size; y <= point.y && i < s.size(); y += size) i = std::min(s.size(),lineEnd(s,i)+1);
            while (i < s.size() && s[i]!='\n')
            {
                auto next = advance(s,i,1);
                const float w = canvas.measure(s.substr(i,next-i),0,size).x;
                if (point.x < w*.5f) break;
                point.x -= w;
                i = next;
            }
            return i;
        }
        Vector2 start(const Node& n,float scale)
        {
            auto pos = n.box.pos + n.padding.start*scale;
            const auto spare = (n.extent-n.padding.total()-n.textSize)*scale;
            if (!flag(n.props["multiline"],false)) pos.y += spare.y*.5f;
            const auto& align = n.props["align"].string_value();
            if (align == "center") pos.x += spare.x*.5f;
            if (align == "right") pos.x += spare.x;
            return pos;
        }
        float zoom(const Node& n) { return n.extent.x > 0 ? n.box.size.x/n.extent.x : 1; }
    }

    bool TextEditor::edit(Node& n,GameCanvas& canvas,float,bool clicked,bool dragging)
    {
        auto& s = n.text;
        if (s != value) { reset(); value = s; anchor = cursor = s.size(); }
        auto& io = ImGui::GetIO();
        const bool multiline = flag(n.props["multiline"],false), numeric = flag(n.props["numeric"],false);
        const float scale = zoom(n), size = n.fontSize*scale;
        auto key = [](ImGuiKey k){ return ImGui::IsKeyPressed(k); };
        auto move = [&](size_t i){ cursor = i; if (!io.KeyShift) anchor = i; };
        if (clicked || dragging)
        {
            cursor = locate(canvas,s,Vector2(io.MousePos.x,io.MousePos.y)-start(n,scale)+scroll,size);
            if (clicked && !io.KeyShift) anchor = cursor;
        }
        auto save = [&](auto& stack) {
            if (stack.size()==64) stack.pop_front();
            stack.push_back({s,cursor,anchor});
        };
        auto restore = [&](auto& from,auto& to) {
            if (from.empty()) return;
            save(to);
            s = std::move(from.back().text); cursor = from.back().cursor; anchor = from.back().anchor;
            from.pop_back();
        };
        auto replace = [&](std::string_view incoming) {
            const auto lo = std::min(anchor,cursor), hi = std::max(anchor,cursor);
            const int limit = n.props["maxLength"].int_value();
            int room = limit > 0 ? limit-ImTextCountCharsFromUtf8(s.data(),s.data()+lo)-ImTextCountCharsFromUtf8(s.data()+hi,s.data()+s.size()) : INT_MAX;
            std::string filtered;
            for (size_t i=0; i<incoming.size() && room>0; )
            {
                const auto next = advance(incoming,i,1);
                const unsigned char c = incoming[i];
                if ((c>=32 || (multiline && c=='\n')) && (!numeric || (c>='0' && c<='9')))
                {
                    filtered.append(incoming.substr(i,next-i));
                    --room;
                }
                i = next;
            }
            if (filtered.empty() && (!incoming.empty() || lo==hi)) return;
            save(undo); redo.clear();
            s.replace(lo,hi-lo,filtered);
            anchor = cursor = lo+filtered.size();
        };
        if (io.KeyCtrl)
        {
            if (key(ImGuiKey_A)) { anchor = 0; cursor = s.size(); }
            if (key(ImGuiKey_Z) && !io.KeyShift) restore(undo,redo);
            if (key(ImGuiKey_Y) || (key(ImGuiKey_Z) && io.KeyShift)) restore(redo,undo);
            if ((key(ImGuiKey_C) || key(ImGuiKey_X)) && cursor != anchor)
            {
                const size_t lo = std::min(cursor,anchor);
                ImGui::SetClipboardText(s.substr(lo,std::max(cursor,anchor)-lo).c_str());
                if (key(ImGuiKey_X)) replace({});
            }
            if (key(ImGuiKey_V)) if (auto* text = ImGui::GetClipboardText()) replace(text);
        }
        if (key(ImGuiKey_Home)) move(io.KeyCtrl ? 0 : lineStart(s,cursor));
        if (key(ImGuiKey_End)) move(io.KeyCtrl ? s.size() : lineEnd(s,cursor));
        if (key(ImGuiKey_LeftArrow)) move(!io.KeyShift && cursor!=anchor ? std::min(cursor,anchor) : advance(s,cursor,-1));
        if (key(ImGuiKey_RightArrow)) move(!io.KeyShift && cursor!=anchor ? std::max(cursor,anchor) : advance(s,cursor,1));
        if (multiline && (key(ImGuiKey_UpArrow) || key(ImGuiKey_DownArrow)))
        {
            auto p = offset(canvas,s,cursor,size);
            p.y += size*(key(ImGuiKey_UpArrow) ? -.5f : 1.5f);
            move(locate(canvas,s,p,size));
        }
        if (key(ImGuiKey_Backspace) || key(ImGuiKey_Delete))
        {
            const auto old = anchor;
            if (cursor==anchor) anchor = advance(s,cursor,key(ImGuiKey_Backspace) ? -1 : 1);
            if (anchor != cursor)
            {
                replace({});
                undo.back().anchor = old;
            }
        }
        if (multiline && key(ImGuiKey_Enter)) replace("\n");
        if ((!io.KeyCtrl || io.KeyAlt) && !io.InputQueueCharacters.empty())
        {
            std::string input;
            for (auto c : io.InputQueueCharacters)
            {
                char bytes[5];
                input.append(bytes,ImTextCharToUtf8(bytes,c));
            }
            replace(input);
            io.InputQueueCharacters.resize(0);
        }
        if (value == s) return false;
        value = s;
        return true;
    }

    void TextEditor::paint(const Node& n,GameCanvas& canvas,Vector2,UIColor ink,float,bool focused)
    {
        const float scale = zoom(n), size = n.fontSize*scale;
        const Vector2 min = n.box.pos+n.padding.start*scale, max = n.box.pos+n.box.size-n.padding.end*scale;
        GameCanvas::Clip clip(min,max);
        Vector2 pos = start(n,scale);
        if (focused)
        {
            auto caret = pos + offset(canvas,n.text,cursor,size);
            scroll.x = std::max(0.f,std::max(caret.x-max.x+2,std::min(scroll.x,caret.x-min.x)));
            scroll.y = std::max(0.f,std::max(caret.y-max.y+size,std::min(scroll.y,caret.y-min.y)));
            pos -= scroll; caret -= scroll;
            auto& ime = ImGui::GetCurrentContext()->PlatformImeData;
            ime.WantVisible = ime.WantTextInput = true;
            ime.ViewportId = ImGui::GetMainViewport()->ID;
            ime.InputPos = {caret.x,caret.y}; ime.InputLineHeight = size;
            const size_t hi = std::max(anchor,cursor);
            for (size_t i = std::min(anchor,cursor); i < hi; )
            {
                const auto end = std::min(hi,lineEnd(n.text,i));
                const auto a = pos + offset(canvas,n.text,i,size);
                auto b = pos + offset(canvas,n.text,end,size);
                if (end < hi) b.x = max.x;
                canvas.fill(a,b+Vector2(0,size),rgba(80,154,220,128));
                i = end+1;
            }
            if (std::fmod(ImGui::GetTime(),1.) < .65) canvas.fill(caret,caret+Vector2(1,size),ink);
        }
        if (n.text.empty()) canvas.text(pos,(ink&0xffffff)|((ink>>25)<<24),n.props["placeholder"].string_value(),0,size);
        else canvas.text(pos,ink,n.text,0,size);
    }
}
