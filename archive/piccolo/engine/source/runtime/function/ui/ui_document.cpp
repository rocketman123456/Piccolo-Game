#include "ui_document.h"
#include "ui_media.h"
#include "ui_resource.h"
#include "ui_tree.h"
#include "ui_manager.h"
#include "ui_motion.h"
#include "ui_text.h"
#include <unordered_map>
#include <optional>
#include <imgui.h>
#include <imgui_internal.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <stdexcept>

namespace Piccolo
{
    namespace
    {
        using namespace UI;
        using Clock = std::chrono::steady_clock;
        struct Capture
        {
            ImGuiContext* context {};
            int frame {-1};
            bool mouse {}, keyboard {};
        };
        thread_local Capture capture;
        void consume(bool mouse, bool keyboard)
        {
            if (capture.context != ImGui::GetCurrentContext() || capture.frame != ImGui::GetFrameCount())
                capture = {ImGui::GetCurrentContext(), ImGui::GetFrameCount()};
            capture.mouse |= mouse;
            capture.keyboard |= keyboard;
        }
        bool inside(const Node& n, Vector2 p) { return n.clip.contains(p) && n.box.contains(p); }
        struct Pending
        {
            std::string name;
            int value;
            std::optional<UIDragEvent> drop;
        };
    }

    struct UIDocument::State
    {
        UI::Resources resources;
        std::filesystem::path file;
        Clock::time_point poll;
        std::string error, focus, pressed, hover, animation, target;
        TextEditor editor;
        UIStats stats;
        bool rebuild {true}, animated {}, transformed {}, endSent {};
        float duration {};
        bool paused {}, ready {};
        void timeline(const Json& node, bool top)
        {
            const auto& tracks = node["animations"];
            animated |= (!top && !tracks.object_items().empty()) || tracks["selected"].is_array() ||
                        tracks["hover"].is_array() || tracks["pressed"].is_array() || tracks["disabled"].is_array();
            const auto& keys = tracks[animation].array_items();
            if (!keys.empty())
            {
                const float span = number(keys.back()["time"]);
                duration = std::max(duration,number(node["delay"]) + span*(animation != "exit" && flag(node["pingPong"],false) ? 2 : 1));
            }
            for (const auto& child : node["children"].array_items()) timeline(child,false);
            if (node["row"].is_object()) timeline(node["row"],false);
        }
        std::string modal;
        std::vector<std::pair<std::string,std::string>> returnFocus;
        std::unordered_map<std::string,Node*> index;
        std::map<std::string,std::function<void(const UIDragEvent&)>> drops;
        std::vector<Frame> effects;
        struct Transition { std::string name; float start {}; };
        std::unordered_map<std::string,Transition> transitions;
        float clock {};
        void changeFocus(const std::string& id)
        {
            if (focus != id) { editor.reset(); focus = id; }
        }
        UI::Values data;
        std::map<std::string,Event> events;
        std::map<std::string,Paint> paints;
        std::map<std::string,float> pendingScroll;
        bool watch {}, shown {true}, dirty {true}, active {}, dragging {};
        float elapsed {}, unit {}, baseFont {};
        UIRect viewport;
        Node root;
        std::vector<Node*> order;

        Node* find(const std::string& id) const
        {
            if (id.empty()) return nullptr;
            const auto it = index.find(id);
            return it == index.end() ? nullptr : it->second;
        }
        void place(bool structure = false)
        {
            order.clear();
            transformed = false;
            if (active) root.place(viewport.pos,viewport,order);
            stats.placed += int(order.size());
            if (structure || index.size() != order.size())
            {
                index.clear();
                index.reserve(order.size());
                for (auto* n : order) index.emplace(n->id,n);
                for (auto it = transitions.begin(); it != transitions.end(); )
                    if (!find(it->first)) it = transitions.erase(it); else ++it;
            }
        }
        bool motionDirty {true}, moving {};
        std::string lastFocus, lastHover, lastPress;
        void transform(Node& n, Frame inherited, UIRect clip, size_t& i, float time);
        void animate(float time);
        void layout(GameCanvas& canvas, UIRect view, float scale)
        {
            const bool resize = view.size != viewport.size || unit != scale || baseFont != canvas.fontSize();
            const bool move = view.pos != viewport.pos;
            viewport = view;
            unit = scale;
            baseFont = canvas.fontSize();
            int level = 0;
            root.stats = &stats;
            if (rebuild || (dirty && !active))
            {
                active = root.bind(resources.root,data,"root",file.parent_path());
                level = 3;
            }
            else if (dirty) level = root.refresh(data,file.parent_path());
            active = flag(root.props["visible"]);
            if (active && (level >= 2 || resize))
            {
                root.measure(canvas,view.size,unit);
                if (root.updateWindow(data,file.parent_path())) { root.measure(canvas,view.size,unit); level=3; }
            }
            motionDirty |= dirty || moving || lastFocus != focus || lastHover != hover || lastPress != pressed;
            if (level || resize || move || (transformed && motionDirty)) place(level >= 3 || resize);
            rebuild = dirty = false;
            if (!pendingScroll.empty())
            {
                for (const auto& [id,y] : pendingScroll)
                    if (auto* n = find(id)) n->scrollY = std::clamp(y,0.f,n->overflow.y);
                pendingScroll.clear();
                scrollLayout();
            }
            if (!target.empty()) revealTarget();
        }
        void scrollLayout()
        {
            const bool changed = active && root.updateWindow(data,file.parent_path());
            if (changed) { GameCanvas canvas; root.measure(canvas,viewport.size,unit); }
            place(changed);
        }
        void revealTarget()
        {
            UIRect area;
            if (active && root.reveal(target,area)) scrollLayout();
            target.clear();
        }
        void input(std::vector<Pending>& queue, bool pointer, bool keyboard);
        void paint(GameCanvas& canvas, const Frame& frame, bool pointer, bool keyboard);
        bool prepare(UIDocument& doc, Vector2 origin, Vector2 size, float scale);
        void render(bool pointer, bool keyboard);
        std::string dropdown;
        int optionIndex{};
        UIRect menu(const Node& n) const
        {
            const float height=n.box.size.y*n.props["options"].array_items().size();
            const auto bottom=n.box.pos.y+n.box.size.y;
            return {{n.box.pos.x,bottom+height<=screen.pos.y+screen.size.y ? bottom : std::max(screen.pos.y,n.box.pos.y-height)},
                    {n.box.size.x,height}};
        }
        Frame currentFrame;
        UIRect screen;
        Clock::time_point started;
    };

    void UIDocument::State::transform(Node& n, Frame inherited, UIRect clip, size_t& i, float time)
    {
        const auto& props = n.props;
        const auto& tracks = props["animations"];
        auto combine = [&](const Frame& effect) {
            const auto pivot = n.box.pos + n.box.size*.5f;
            inherited.translation += (pivot*(1-effect.scale) + effect.translation*unit)*inherited.scale;
            inherited.scale *= effect.scale;
            inherited.tint = effect.apply(inherited.tint);
        };
        auto local = [&](const Json::array& keys,float at,bool repeat = true) {
            if (keys.empty()) return;
            const float length = number(keys.back()["time"])*(repeat && flag(props["pingPong"],false) ? 2 : 1);
            moving |= !paused && (at < number(props["delay"]) + length || (repeat && flag(props["loop"],false)));
            combine(sample(keys,at,props,repeat));
        };
        if (&n != &root) local(tracks[animation].array_items(),time,animation != "exit");
        const bool selected = animation != "selected" && (focus == n.id || flag(props["selected"],false));
        if (selected)
        {
            if (!n.highlighted) n.highlightTime = 0;
            const auto& keys = tracks["selected"].is_array() ? tracks["selected"] : resources.root["animations"]["selected"];
            local(keys.array_items(),paused ? time : n.highlightTime);
            if (!paused && n.highlightFrame!=ImGui::GetFrameCount())
            {
                n.highlightTime += ImGui::GetIO().DeltaTime;
                n.highlightFrame=ImGui::GetFrameCount();
            }
        }
        n.highlighted = selected;
        if (tracks["hover"].is_array() || tracks["pressed"].is_array() || tracks["disabled"].is_array())
        {
            const char* name = !n.enabled ? "disabled" : pressed == n.id ? "pressed" : hover == n.id ? "hover" : "normal";
            auto& state = transitions[n.id];
            if (state.name != name) { state.name = name; state.start = clock; }
            if (animation != name) local(tracks[name].array_items(),clock-state.start);
        }
        effects[i++] = inherited;
        n.box.pos = n.box.pos*inherited.scale + inherited.translation;
        n.box.size *= inherited.scale;
        n.clip = clip;
        if (n.scroller || flag(props["clip"],false))
        {
            auto end = clip.pos + clip.size;
            end.makeFloor(n.box.pos+n.box.size-n.padding.end*inherited.scale);
            clip.pos.makeCeil(n.box.pos+n.padding.start*inherited.scale);
            clip.size = {std::max(0.f,end.x-clip.pos.x),std::max(0.f,end.y-clip.pos.y)};
        }
        for (auto& child : n.children) transform(child,inherited,clip,i,time);
    }

    void UIDocument::State::animate(float time)
    {
        if (!animated || !active || transformed) return;
        moving = motionDirty = false;
        lastFocus = focus;
        lastHover = hover;
        lastPress = pressed;
        effects.resize(order.size());
        size_t i = 0;
        auto end = viewport.pos + viewport.size;
        end.makeFloor(screen.pos+screen.size);
        auto start = viewport.pos;
        start.makeCeil(screen.pos);
        transform(root,{},UIRect{start,end-start},i,time);
        transformed = true;
    }

    void UIDocument::State::input(std::vector<Pending>& queue, bool pointer, bool keyboard)
    {
        auto& io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
        const Vector2 mouse(io.MousePos.x,io.MousePos.y);
        hover.clear();
        Node* wheel = nullptr;
        size_t first = 0;
        for (size_t i = order.size(); i > 0; --i)
        {
            auto& n = *order[i-1];
            if (pointer && screen.contains(mouse) && inside(n,mouse))
            {
                if (hover.empty() && n.focusable) hover = n.id;
                if (!wheel && n.scroller && n.enabled) wheel = &n;
            }
            if (n.type == "Popup") { first = i-1; break; }
        }
        auto emit = [&](const std::string& name,int index) { if (!name.empty()) queue.push_back({name,index}); };
        const auto popup = order[first]->type == "Popup" ? order[first]->id : std::string();
        if (modal != popup)
        {
            while (!returnFocus.empty() && !find(modal))
            {
                changeFocus(returnFocus.back().second);
                modal = returnFocus.back().first;
                returnFocus.pop_back();
            }
            if (!popup.empty() && modal != popup)
            {
                returnFocus.emplace_back(modal,focus);
                changeFocus({});
            }
            modal = popup;
            pressed.clear();
        }
        if (!dropdown.empty())
        {
            auto* n=find(dropdown);
            const int count=n ? int(n->props["options"].array_items().size()) : 0;
            if (!count || focus!=dropdown || !n->enabled) dropdown.clear();
            else
            {
                const auto box=menu(*n);
                consume(true,true);
                const bool over=pointer && box.contains(mouse);
                if (over) optionIndex=int((mouse.y-box.pos.y)/std::max(1.f,n->box.size.y));
                if (keyboard && (ImGui::IsKeyPressed(ImGuiKey_DownArrow) || ImGui::IsKeyPressed(ImGuiKey_GamepadDpadDown))) ++optionIndex;
                if (keyboard && (ImGui::IsKeyPressed(ImGuiKey_UpArrow) || ImGui::IsKeyPressed(ImGuiKey_GamepadDpadUp))) --optionIndex;
                optionIndex=(optionIndex+count)%count;
                const bool click=pointer && ImGui::IsMouseClicked(0);
                if ((click && over) || (keyboard && (ImGui::IsKeyPressed(ImGuiKey_Enter,false) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceDown,false))))
                {
                    const auto& key=n->props["bind"].string_value();
                    data[key.empty()?n->id:key]=optionIndex;
                    dirty=true;
                    emit(n->props["onChange"].string_value(),optionIndex);
                    dropdown.clear();
                }
                if (click || ImGui::IsKeyPressed(ImGuiKey_Escape,false) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight,false)) dropdown.clear();
                return;
            }
        }
        if (keyboard && (ImGui::IsKeyPressed(ImGuiKey_Escape,false) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight,false)))
        {
            if (!pressed.empty())
            {
                if (auto* n = find(pressed)) emit(n->props["onCancel"].string_value(),n->index);
                pressed.clear();
                dragging = false;
            }
            else
            {
                emit(order[first]->props["onCancel"].string_value(),order[first]->index);
                changeFocus({});
            }
            consume(false,true);
            return;
        }
        const bool clicked = pointer && !io.AppFocusLost && io.AppAcceptingEvents && ImGui::IsMouseClicked(0);
        if (!pointer || io.AppFocusLost || !io.AppAcceptingEvents) { pressed.clear(); dragging = false; }
        if (clicked)
        {
            if (hover != focus)
            {
                changeFocus(hover);
                if (auto* n = find(hover)) emit(n->props["onFocus"].string_value(),n->index);
            }
            pressed = hover;
            dragging = false;
            if (auto* n = find(pressed)) emit(n->props["onPress"].string_value(),n->index);
        }
        consume(pointer && (!hover.empty() || !pressed.empty() || wheel),false);
        auto activate = [&](Node& n,int direction,bool pointerAction) {
            const auto& p = n.props;
            const auto& kind = p["control"].string_value();
            const auto& v = n.boundValue;
            auto binding = p["bind"].string_value();
            if (binding.empty()) binding = n.id;
            Json next;
            const float ratio = std::clamp((mouse.x-n.box.pos.x)/std::max(1.f,n.box.size.x),0.f,1.f);
            if (p["toggleKey"].is_string()) { binding=p["toggleKey"].string_value(); next=!p["expanded"].bool_value(); }
            else if (kind=="Checkbox" || kind=="Toggle") next=!v.bool_value();
            else if (kind=="Radio") next=p["option"];
            else if (kind=="Stepper" || kind=="Slider")
            {
                const float low=number(p["min"]), high=std::max(low,number(p["max"],kind=="Slider" ? 1.f : 100.f));
                const float step=std::max(.00001f,number(p["step"],kind=="Slider" ? .01f : 1.f));
                const float amount = pointerAction && kind=="Slider" ? low+std::round(ratio*(high-low)/step)*step :
                    number(v,low)+step*(pointerAction && ratio<.5f ? -1 : direction);
                next=std::clamp(amount,low,high);
            }
            else if (kind=="Dropdown" && !p["options"].array_items().empty())
            {
                dropdown=n.id; optionIndex=v.int_value();
            }
            else if (kind=="Tabs")
            {
                const int count=int(p["options"].array_items().size());
                if (count) next=pointerAction && kind=="Tabs" ? std::min(count-1,int(ratio*count)) : (v.int_value()+direction+count)%count;
            }
            if (!next.is_null() && next!=v)
            {
                data[binding]=next; dirty=true;
                emit(p["onChange"].string_value(),next.is_bool() ? int(next.bool_value()) : next.int_value());
            }
        };
        auto begin = order.begin() + first;
        if (auto* n = find(pressed); n && n->focusable && std::find(begin,order.end(),n) != order.end())
        {
            if (ImGui::IsMouseDragging(0) && (n->props["onDrag"].is_string() || !n->props["payload"].is_null()))
            {
                dragging = true;
                emit(n->props["onDrag"].string_value(),n->index);
            }
            if (n->props["control"].string_value()=="Slider" && io.MouseDown[0]) activate(*n,1,true);
            if (ImGui::IsMouseReleased(0))
            {
                if (dragging)
                {
                    if (auto* dest = find(hover); dest && dest->props["onDrop"].is_string())
                        queue.push_back({dest->props["onDrop"].string_value(),n->index,
                            UIDragEvent{n->id,dest->id,n->index,dest->index,mouse,n->props["payload"]}});
                }
                else if (hover == pressed) { activate(*n,1,true); emit(n->action,n->index); }
            }
        }
        if (!io.MouseDown[0]) { pressed.clear(); dragging = false; }
        auto key = [&](ImGuiKey k){ return keyboard && ImGui::IsKeyPressed(k); };
        auto* field = find(focus);
        auto current = field ? std::find(begin,order.end(),field) : order.end();
        if (current == order.end() || !field->focusable) { changeFocus({}); field = nullptr; current = order.end(); }
        const bool editing = field && field->type == "Input";
        const bool tab = key(ImGuiKey_Tab);
        const int dx = int((!editing && key(ImGuiKey_RightArrow)) || key(ImGuiKey_GamepadDpadRight)) -
                       int((!editing && key(ImGuiKey_LeftArrow)) || key(ImGuiKey_GamepadDpadLeft));
        const bool vertical = !editing || !flag(field->props["multiline"],false);
        const int dy = int((vertical && key(ImGuiKey_DownArrow)) || key(ImGuiKey_GamepadDpadDown)) -
                       int((vertical && key(ImGuiKey_UpArrow)) || key(ImGuiKey_GamepadDpadUp));
        if (dx && field && field->props["control"].is_string() && field->type=="Button") activate(*field,dx,false);
        else if (tab || dx || dy)
        {
            Node* next = nullptr;
            const bool backwards = tab ? io.KeyShift : dx < 0 || dy < 0;
            auto eligible = [](Node* n){ return n && n->focusable && !n->pointerOnly; };
            if (field && !tab)
            {
                const char* direction = dx ? (dx < 0 ? "left" : "right") : (dy < 0 ? "up" : "down");
                auto* linked = find(field->props["nav"][direction].string_value());
                if (eligible(linked) && std::find(begin,order.end(),linked) != order.end()) next = linked;
                else
                {
                    float best = FLT_MAX;
                    const auto center = field->box.pos + field->box.size*.5f;
                    const auto scope = field->id.substr(0,field->id.rfind('.'));
                    const auto* list = find(scope);
                    bool sameList = false;
                    for (auto it = begin; it != order.end(); ++it)
                    {
                        auto* n = *it;
                        if (!eligible(n)) continue;
                        const auto delta = n->box.pos + n->box.size*.5f - center;
                        const float forward = dx ? dx*delta.x : dy*delta.y;
                        const float side = dx ? std::abs(delta.y) : std::abs(delta.x);
                        if (forward <= 0 || side > forward*2) continue;
                        const bool sibling = list && list->type == "List" && n->id.compare(0,scope.size(),scope) == 0 &&
                                             n->id.size() > scope.size() && n->id[scope.size()] == '.';
                        const float score = forward + side*3;
                        if ((sibling && !sameList) || (sibling == sameList && score < best))
                        { best = score; next = n; sameList = sibling; }
                    }
                }
            }
            else
            {
                const size_t count = order.size()-first;
                size_t i = current == order.end() ? (backwards ? 0 : count-1) : size_t(current-begin);
                for (size_t step = 0; step < count; ++step)
                {
                    i = (i + (backwards ? count-1 : 1)) % count;
                    if (eligible(order[first+i])) { next = order[first+i]; break; }
                }
            }
            if (next)
            {
                changeFocus(next->id);
                target = focus;
                emit(next->props["onFocus"].string_value(),next->index);
                const auto wheelId = wheel ? wheel->id : std::string();
                revealTarget();
                wheel = find(wheelId);
            }
        }
        if (auto* n = find(focus); keyboard && n && !n->pointerOnly)
        {
            if ((ImGui::IsKeyPressed(ImGuiKey_Enter,false) && !flag(n->props["multiline"],false)) ||
                ImGui::IsKeyPressed(ImGuiKey_GamepadFaceDown,false)) { activate(*n,1,false); emit(n->action,n->index); }
            if (n->type == "Input")
            {
                consume(false,true);
                ImGui::SetNextFrameWantCaptureKeyboard(true);
                GameCanvas canvas;
                UIFontScope font(n->font);
                if (editor.edit(*n,canvas,unit,clicked,pressed == focus && ImGui::IsMouseDragging(0)))
                {
                    const auto& binding = n->props["bind"].string_value();
                    data[binding.empty() ? n->id : binding] = n->text;
                    dirty = true;
                    emit(n->props["onChange"].string_value(),n->index);
                }
            }
        }
        const int page = int(key(ImGuiKey_PageDown) || key(ImGuiKey_GamepadR2)) - int(key(ImGuiKey_PageUp) || key(ImGuiKey_GamepadL2));
        if (page && !wheel)
            for (size_t i = first; i < order.size(); ++i)
                if (order[i]->scroller && !order[i]->pointerOnly && order[i]->enabled) { wheel = order[i]; break; }
        if (wheel && (io.MouseWheel || (page && !wheel->pointerOnly)))
        {
            const float dy = -io.MouseWheel*baseFont*3*unit + (wheel->pointerOnly ? 0 : page*wheel->extent.y);
            wheel->scrollY = std::clamp(wheel->scrollY+dy,0.f,wheel->overflow.y);
            emit(wheel->props["onScroll"].string_value(),int(wheel->scrollY));
            scrollLayout();
        }
    }

    void UIDocument::State::paint(GameCanvas& canvas, const Frame& base, bool pointer, bool keyboard)
    {
        for (size_t i = 0; i < order.size(); ++i)
        {
            auto& n = *order[i];
            const auto& p = n.props;
            const auto at = n.box.pos, end = at+n.box.size, clipEnd = n.clip.pos+n.clip.size;
            if (at.x >= clipEnd.x || at.y >= clipEnd.y || end.x <= n.clip.pos.x || end.y <= n.clip.pos.y) continue;
            GameCanvas::Clip clip(n.clip.pos,clipEnd);
            ++stats.visible;
            const auto effect = transformed ? effects[i] : Frame{};
            Frame frame = base;
            frame.tint = effect.apply(frame.tint);
            const float unit = this->unit*effect.scale;
            auto shade = [&](const char* key,UIColor fallback = 0){ return frame.apply(color(p[key],fallback)); };
            const bool hot = pointer && hover == n.id, focused = keyboard && focus == n.id;
            auto& vertices = ImGui::GetForegroundDrawList()->VtxBuffer;
            const float radius = number(p["radius"])*unit;
            if (p["shadow"].is_array()) canvas.fill(at+Vector2(3*unit),end+Vector2(3*unit),shade("shadow"),radius);
            UIColor bg = color(p["background"],0);
            if (hot || focused) bg = color(p["hover"],bg ? bg : rgba(128,150,180,60));
            if (pointer && pressed == n.id) bg = color(p["pressed"],bg);
            if (bg) canvas.fill(at,end,frame.apply(bg),radius);
            if (!n.image.empty()) drawUIImage(n.image,at,n.box.size,number(p["slice"]),shade("tint",0xffffffff),unit);
            if (!p["border"].is_null() || (focused && !n.pointerOnly))
                canvas.outline(at,end,focused && !n.pointerOnly ? shade("focusColor",rgba(255,210,115)) : shade("border"));
            auto ink = color(p["color"],0xffffffff);
            if (flag(p["selected"],false)) ink = color(p["selectedColor"],rgba(255,210,115));
            if (!n.enabled) ink = color(p["disabledColor"],rgba(155,155,155));
            ink = frame.apply(ink);
            if (p["control"].string_value()=="Slider")
            {
                const float low=number(p["min"]), high=number(p["max"],1);
                float x = std::clamp((number(n.boundValue,low)-low)/std::max(.00001f,high-low),0.f,1.f)*n.box.size.x;
                const auto middle = at+Vector2(0,n.box.size.y*.5f);
                canvas.fill(middle-Vector2(0,2*unit),middle+Vector2(n.box.size.x,2*unit),shade("track",rgba(90,100,110)));
                canvas.fill(middle+Vector2(x-3*unit,-7*unit),middle+Vector2(x+3*unit,7*unit),ink);
            }
            if (n.type == "Progress")
            {
                const auto room = n.box.size-n.padding.total()*effect.scale;
                const auto start = at+n.padding.start*effect.scale;
                canvas.fill(start,start+Vector2(room.x*std::clamp(number(p["value"]),0.f,1.f),room.y),ink,radius);
            }
            if (!n.text.empty() || n.type == "Input")
            {
                UIFontScope font(n.font);
                auto pos = at+n.padding.start*effect.scale;
                const auto spare = (n.extent-n.padding.total()-n.textSize)*effect.scale;
                const auto& align = p["align"].string_value();
                if (align == "center") pos.x += spare.x*.5f;
                if (align == "right") pos.x += spare.x;
                if (n.type == "Button" || n.type == "Input" || p["valign"].string_value()=="center") pos.y += spare.y*.5f;
                GameCanvas::Clip textClip(at,end);
                if (n.type == "Input") editor.paint(n,canvas,pos,ink,unit,focused);
                else canvas.text(pos,ink,n.text,n.wrap*effect.scale,n.fontSize*effect.scale);
            }
            if (auto it = paints.find(n.id); it != paints.end())
            {
                const int first = vertices.Size;
                it->second(canvas,n.box);
                if (frame.opacity != 1 || frame.tint != 0xffffffff)
                    for (int i = first; i < vertices.Size; ++i) vertices[i].col = frame.apply(vertices[i].col);
            }
        }
        if (!dropdown.empty()) if (const auto* n=find(dropdown))
        {
            const auto box=menu(*n);
            int i=0;
            for (const auto& option:n->props["options"].array_items())
            {
                const auto p=box.pos+Vector2(0,n->box.size.y*i);
                canvas.fill(p,p+n->box.size,i==optionIndex ? rgba(39,98,83) : rgba(33,47,49));
                canvas.text(p+Vector2(6,3)*unit,rgba(255,240,203),option.string_value(),0,n->fontSize);
                ++i;
            }
        }
    }

    UIDocument::UIDocument() : m(std::make_unique<State>()) {}
    UIDocument::~UIDocument() = default;
    UIDocument::UIDocument(UIDocument&&) noexcept = default;
    UIDocument& UIDocument::operator=(UIDocument&&) noexcept = default;
    UIDocument::UIDocument(const UIDocument& other) : m(std::make_unique<State>(*other.m))
    {
        m->place(true);
        for (auto* n : m->order) n->stats = &m->stats;
        m->root.stats = &m->stats;
    }
    UIDocument& UIDocument::operator=(const UIDocument& other) { return *this = UIDocument(other); }

    bool UIDocument::replace(const Json* root, const std::filesystem::path& path)
    {
        UI::Resources resource;
        try { resource.compile(root,path); }
        catch (const std::runtime_error& e)
        {
            m->error = e.what();
            if (m->resources.root.is_null() || (m->watch && !root && path == m->file))
            {
                m->resources.files = std::move(resource.files);
                m->file = path;
                m->watch = !root;
            }
            return false;
        }
        const bool initial = m->resources.root.is_null();
        m->resources = std::move(resource);
        m->file = path;
        m->watch = !root;
        m->dirty = m->rebuild = true;
        m->error.clear();
        if (initial) play("enter");
        else
        {
            m->duration = 0;
            m->animated = false;
            m->timeline(m->resources.root,true);
        }
        m->pressed.clear();
        m->hover.clear();
        m->dropdown.clear();
        return true;
    }
    bool UIDocument::load(const std::filesystem::path& file) { return replace(nullptr,file); }
    bool UIDocument::build(const Json& root,const std::filesystem::path& file) { return replace(&root,file); }
    const std::string& UIDocument::error() const { return m->error; }
    void UIDocument::set(const std::string& key,const Json& value)
    {
        auto& previous = m->data[key];
        if (previous != value) { previous = value; m->dirty = true; }
    }
    const Json& UIDocument::get(const std::string& key) const
    {
        static const Json empty;
        auto it = m->data.find(key);
        return it == m->data.end() ? empty : it->second;
    }
    void UIDocument::on(const std::string& name,Event callback) { m->events.insert_or_assign(name,std::move(callback)); }
    void UIDocument::custom(const std::string& id,Paint callback) { m->paints.insert_or_assign(id,std::move(callback)); }
    void UIDocument::onDrop(const std::string& name,std::function<void(const UIDragEvent&)> callback)
    {
        m->drops.insert_or_assign(name,std::move(callback));
    }
    void UIDocument::focus(const std::string& id) { m->changeFocus(id); m->target = id; }
    std::string UIDocument::focused() const { return m->focus; }
    const UIStats& UIDocument::stats() const { return m->stats; }
    Json UIDocument::inspect(const std::string& id) const
    {
        const auto* n = m->find(id);
        if (!n) return {};
        auto box = [](UIRect b){ return Json::array{b.pos.x,b.pos.y,b.size.x,b.size.y}; };
        return Json::object{{"id",id},{"type",n->type},{"rect",box(n->box)},{"clip",box(n->clip)},
            {"props",n->props},{"text",n->text},{"index",n->index},{"scrollY",n->scrollY},
            {"focus",id==m->focus},{"hover",id==m->hover},{"pressed",id==m->pressed},{"enabled",n->enabled}};
    }
    void UIDocument::seek(float seconds)
    {
        m->elapsed = std::max(seconds,0.f);
        m->motionDirty = m->paused = m->shown = true;
    }
    void UIDocument::play(const std::string& name)
    {
        m->animation = name;
        m->motionDirty = true;
        m->elapsed = m->duration = 0;
        m->paused = m->endSent = m->animated = false;
        m->timeline(m->resources.root,true);
    }
    void UIDocument::show()
    {
        if (m->shown && m->animation != "exit") return;
        m->shown = true;
        play("enter");
    }
    void UIDocument::hide()
    {
        if (!m->shown || m->animation == "exit") return;
        m->changeFocus({});
        m->pressed.clear();
        m->hover.clear();
        play("exit");
        if (!m->duration) m->shown = false;
    }
    bool UIDocument::visible() const { return m->shown; }
    UIRect UIDocument::rect(const std::string& id) const
    {
        if (const auto* n = m->find(id); n && m->shown) return n->box;
        return {};
    }
    std::string UIDocument::hit(Vector2 point) const
    {
        if (m->shown && m->screen.contains(point)) for (auto it = m->order.rbegin(); it != m->order.rend(); ++it)
        {
            if (inside(**it,point)) return (*it)->id;
            if ((*it)->type == "Popup") break;
        }
        return {};
    }
    float UIDocument::scroll(const std::string& id) const
    {
        if (const auto* n = m->find(id)) return n->scrollY;
        return 0;
    }
    void UIDocument::scrollTo(const std::string& id,float pixels) { m->pendingScroll[id] = pixels; }
    void UIDocument::reveal(const std::string& id) { m->target = id; }

    bool UIDocument::State::prepare(UIDocument& doc,Vector2 origin,Vector2 size,float scale)
    {
        stats = {};
        started = Clock::now();
        if (!shown) return false;
        if (watch && started >= poll)
        {
            poll = started + std::chrono::milliseconds(300);
            if (resources.changed()) doc.load(file);
        }
        const auto& source = resources.root;
        if (source.is_null()) return false;
        if (animation == "exit" && !paused && elapsed >= duration)
        {
            shown = false;
            return false;
        }
        const auto& safe = source["safeArea"];
        const Vector2 start(number(safe[0]),number(safe[1])), end(number(safe[2]),number(safe[3]));
        origin += start*scale;
        size -= (start+end)*scale;
        if (size.x <= 0 || size.y <= 0 || scale <= 0)
        {
            order.clear(); index.clear(); rebuild = true;
            return false;
        }
        screen = {origin,size};
        currentFrame = sample(source["animations"][animation].array_items(),elapsed,source,animation != "exit");
        GameCanvas canvas;
        const auto& f = currentFrame;
        layout(canvas,{origin+f.translation*scale+size*((1-f.scale)*.5f),size*f.scale},scale*f.scale);
        animate(elapsed);
        stats.cpuMs = std::chrono::duration<double,std::milli>(Clock::now()-started).count();
        return active && !order.empty();
    }

    void UIDocument::State::render(bool pointer,bool keyboard)
    {
        started = Clock::now();
        GameCanvas canvas;
        std::vector<Pending> queue;
        if ((pointer || keyboard) && animation != "exit") input(queue,pointer,keyboard);
        else { pressed.clear(); hover.clear(); dragging = false; }
        if (dirty || (transformed && (lastFocus!=focus || lastHover!=hover || lastPress!=pressed))) layout(canvas,viewport,unit);
        if (!transformed) animate(elapsed);
        auto& commands = ImGui::GetForegroundDrawList()->CmdBuffer;
        const int before = std::max(0,commands.Size-1);
        const auto previous = commands.empty() ? 0u : commands.back().ElemCount;
        {
            GameCanvas::Clip clip(screen.pos,screen.pos+screen.size);
            paint(canvas,currentFrame,pointer,keyboard);
        }
        stats.nodes = int(order.size());
        for (int i = before; i < commands.Size; ++i)
            if (commands[i].ElemCount > (i == before ? previous : 0u)) ++stats.drawCalls;
        stats.cpuMs += std::chrono::duration<double,std::milli>(Clock::now()-started).count();
        if (!paused)
        {
            elapsed += ImGui::GetIO().DeltaTime;
            clock += ImGui::GetIO().DeltaTime;
            if (!endSent && duration > 0 && elapsed >= duration && (animation == "exit" || !flag(resources.root["loop"],false)))
            {
                endSent = true;
                const auto& done = resources.root["onAnimationEnd"].string_value();
                if (!done.empty()) queue.push_back({done,0});
            }
        }
        // Dispatch after traversal: handlers may replace the tree.
        for (const auto& pending : queue)
        {
            if (pending.drop)
                if (auto it = drops.find(pending.name); it != drops.end())
                {
                    auto callback = it->second;
                    callback(*pending.drop);
                }
            if (auto it = events.find(pending.name); it != events.end())
            {
                auto callback = it->second;
                callback(pending.value);
            }
        }
    }

    void UIDocument::draw(Vector2 origin,Vector2 size,bool interactive,float scale)
    {
        if (m->prepare(*this,origin,size,scale)) m->render(interactive,interactive);
    }

    bool UIManager::capturesKeyboard()
    {
        return ImGui::GetCurrentContext() && capture.context == ImGui::GetCurrentContext() &&
               capture.frame == ImGui::GetFrameCount() && capture.keyboard;
    }
    bool UIManager::capturesMouse()
    {
        return ImGui::GetCurrentContext() && capture.context == ImGui::GetCurrentContext() &&
               capture.frame == ImGui::GetFrameCount() && capture.mouse;
    }
    void UIManager::submit(UIDocument& doc,Layer layer,Vector2 origin,Vector2 size,float scale)
    {
        stack.push_back({&doc,layer,origin,size,scale});
    }
    void UIManager::draw()
    {
        std::stable_sort(stack.begin(),stack.end(),[](const Entry& a,const Entry& b){ return a.layer < b.layer; });
        for (auto& e : stack) e.doc->m->ready = e.doc->m->prepare(*e.doc,e.origin,e.size,e.scale);
        auto& io = ImGui::GetIO();
        const Vector2 mouse(io.MousePos.x,io.MousePos.y);
        UIDocument *pointer = nullptr, *keyboard = nullptr;
        bool retained = false;
        for (auto it = stack.rbegin(); it != stack.rend(); ++it)
        {
            auto& state = *it->doc->m;
            if (!state.ready || it->layer == Layer::Tooltip || it->layer == Layer::Drag) continue;
            bool blocking = it->layer == Layer::Modal || !state.dropdown.empty();
            for (auto* node : state.order)
            {
                blocking |= node->type == "Popup";
                if (!pointer && state.screen.contains(mouse) && (node->focusable || node->scroller) && inside(*node,mouse)) pointer = it->doc;
                if (!keyboard && node->focusable && !node->pointerOnly) keyboard = it->doc;
            }
            if (dragOwner == it->doc && !state.pressed.empty()) pointer = dragOwner;
            retained |= keyboardOwner == it->doc;
            if (blocking)
            {
                if (!pointer) pointer = it->doc;
                if (!keyboard) keyboard = it->doc;
                consume(true,true);
                break;
            }
        }
        if (!retained) keyboardOwner = nullptr;
        if (ImGui::IsMouseClicked(0)) { keyboardOwner = pointer; dragOwner = pointer; }
        if (!io.MouseDown[0]) dragOwner = nullptr;
        if (keyboardOwner) keyboard = keyboardOwner;
        for (auto& e : stack) if (e.doc->m->ready && e.doc->visible())
            e.doc->m->render(e.doc == pointer,e.doc == keyboard);
        stack.clear();
    }
}
