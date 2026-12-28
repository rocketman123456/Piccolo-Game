#include "rule_graph.h"

#include <algorithm>
#include <cmath>
#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

namespace Piccolo::RuleGraph
{
    namespace
    {
        const char* key(Kind k) { return k == Kind::Condition ? "when" : "actions"; }
        const char* title(Kind k) { return k == Kind::Event ? "Event" : k == Kind::Condition ? "Condition" : "Action"; }
        bool same(Node a, Node b) { return a.rule == b.rule && a.kind == b.kind && a.index == b.index; }
        int count(const Json& rule, Kind k) { return int(rule[key(k)].array_items().size()); }
        bool valid(const Json& rules, Node n)
        {
            return n.rule >= 0 && n.rule < int(rules.array_items().size()) && n.index >= 0 &&
                   (n.kind == Kind::Event ? n.index == 0 : n.index < count(rules[n.rule], n.kind));
        }
        void put(Json& object, const char* field, Json value)
        {
            auto fields = object.object_items();
            fields[field] = std::move(value);
            object = std::move(fields);
        }
        void setSteps(Json& rules, Node n, Json::array steps)
        {
            auto list = rules.array_items();
            put(list[n.rule], key(n.kind), std::move(steps));
            rules = std::move(list);
        }
        // The edge into a step can only be connected after a legal predecessor.
        int insertion(const Json& rules, Node step, Node after)
        {
            if (!valid(rules, step) || !valid(rules, after) || step.kind == Kind::Event || same(step, after)) return -1;
            if (step.kind == Kind::Action && step.rule != after.rule && count(rules[step.rule], Kind::Action) == 1) return -1;
            if (after.kind == step.kind) return after.index + 1;
            if (after.kind == Kind::Event && (step.kind == Kind::Condition || !count(rules[after.rule], Kind::Condition))) return 0;
            if (step.kind == Kind::Action && after.kind == Kind::Condition && after.index + 1 == count(rules[after.rule], Kind::Condition)) return 0;
            return -1;
        }
    }

    bool reconnect(Json& rules, Node step, Node after)
    {
        int at = insertion(rules, step, after);
        if (at < 0) return false;
        if (step.rule == after.rule && at > step.index) --at;
        if (step.rule == after.rule && at == step.index) return false;
        auto list = rules.array_items();
        auto source = list[step.rule][key(step.kind)].array_items();
        Json moving = source[step.index];
        source.erase(source.begin() + step.index);
        if (step.rule != after.rule)
        {
            put(list[step.rule], key(step.kind), std::move(source));
            source = list[after.rule][key(step.kind)].array_items();
        }
        source.insert(source.begin() + at, std::move(moving));
        put(list[after.rule], key(step.kind), std::move(source));
        rules = std::move(list);
        return true;
    }

    // Isolated preview of one dispatch, not a play tick. Never invoke extension
    // callbacks (which can mutate the world); stop rather than guess their result.
    Trace trace(const Json& rule, const BehaviorEvent& event, const Json::object& flags, bool alternate)
    {
        if (!event.matches(rule["on"])) return {Status::NoMatch, 0};
        int visited = 1;
        for (const auto& c : rule["when"].array_items())
        {
            ++visited;
            const auto& type = c["type"].string_value();
            if (type == "flag")
            {
                if (!matchesFlag(c, flags)) return {Status::Blocked, visited};
            }
            else if (type == "layer") { if (!matchesLayer(c, alternate)) return {Status::Blocked, visited}; }
            else return {Status::External, visited};
        }
        for (const auto& action : rule["actions"].array_items())
        {
            ++visited;
            const auto& type = action["type"].string_value();
            if (type == "wait") { if (action["seconds"].number_value() > 0) return {Status::Waiting, visited}; }
            else if (type != "set_flag" && type != "set_layer") return {Status::External, visited};
        }
        return {Status::Complete, visited};
    }

    namespace
    {
        struct View
        {
            Node selected, wire;
            ImVec2 pan;
            bool debugging = false, alternate = false, panning = false;
            BehaviorEvent probe {"inspect", "", ""};
            std::string flagText = "{}", flagError, editError;
            Json flags = Json::object{};
        };
        const char* statusText(Status status)
        {
            switch (status)
            {
                case Status::Complete: return "Completes this tick";
                case Status::NoMatch: return "Event does not match";
                case Status::Blocked: return "Condition is false";
                case Status::Waiting: return "Suspends at wait";
                case Status::External: return "Requires live world / extension";
            }
            return "";
        }
        void probeFields(View& view)
        {
            ImGui::TextWrapped("Isolated first-tick preview per rule. Green = reached; orange = stopped. No actions are executed.");
            ImGui::InputText("Probe event", &view.probe.name);
            ImGui::InputText("Probe id", &view.probe.id);
            ImGui::InputText("Probe target", &view.probe.target);
            ImGui::Checkbox("Alternate layer", &view.alternate);
            if (ImGui::InputText("Initial flags (JSON object)", &view.flagText))
            {
                view.flagError.clear();
                view.flags = Json::parse(view.flagText, view.flagError);
                if (view.flagError.empty() && !view.flags.is_object()) view.flagError = "Expected a JSON object";
            }
            if (!view.flagError.empty()) ImGui::TextWrapped("%s", view.flagError.c_str());
        }
        // A single ImGui item captures the entire canvas. No invisible node
        // widgets extend the enclosing child/popup scroll range as the user pans.
        bool canvas(Json& rules, View& v)
        {
            const float em = ImGui::GetFontSize(), w = em * 9.5f, h = em * 3.1f, gap = em * 2.4f;
            const ImVec2 size(std::max(32.f, ImGui::GetContentRegionAvail().x), em * 13.f);
            ImGui::InvisibleButton("##canvas", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle);
            const ImVec2 min = ImGui::GetItemRectMin(), max = ImGui::GetItemRectMax(), mouse = ImGui::GetMousePos();
            const bool hover = ImGui::IsItemHovered(), active = ImGui::IsItemActive();
            if (hover && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) v.panning = true;
            if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) v.panning = false;
            if (active && (ImGui::IsMouseDragging(ImGuiMouseButton_Middle) ||
                           (v.panning && ImGui::IsMouseDragging(ImGuiMouseButton_Left))))
            {
                v.pan.x += ImGui::GetIO().MouseDelta.x;
                v.pan.y += ImGui::GetIO().MouseDelta.y;
            }
            auto* d = ImGui::GetWindowDrawList();
            d->PushClipRect(min, max, true);
            d->AddRectFilled(min, max, ImGui::GetColorU32(ImGuiCol_FrameBg), 4);
            Node drop;
            for (int r = 0; r < int(rules.array_items().size()); ++r)
            {
                const auto& rule = rules[r];
                float x = min.x + v.pan.x + em, y = min.y + v.pan.y + em + r * (h + em * 1.9f);
                if (y > max.y || y + h + em < min.y) continue;
                const bool debug = v.debugging && v.flagError.empty();
                const Trace t = debug ? trace(rule, v.probe, v.flags.object_items(), v.alternate) : Trace{Status::NoMatch, 0};
                int order = 0;
                auto node = [&](Node n, const Json& data) {
                    const float mid = y + h * .5f;
                    const ImVec2 a{x,y}, b{x+w,y+h};
                    const ImU32 accent = n.kind == Kind::Event ? IM_COL32(105,165,251,255) :
                                         n.kind == Kind::Condition ? IM_COL32(242,187,89,255) : IM_COL32(158,207,144,255);
                    if (order && x >= min.x && x-gap <= max.x)
                    {
                        const ImU32 color = order < t.visited ? IM_COL32(105,220,150,255) : ImGui::GetColorU32(ImGuiCol_TextDisabled);
                        d->AddLine({x-gap,mid},{x,mid},color,2);
                        d->AddTriangleFilled({x,mid},{x-7,mid-4},{x-7,mid+4},color);
                    }
                    if (b.x >= min.x && a.x <= max.x)
                    {
                        const bool hit = hover && ImGui::IsMouseHoveringRect(a,b);
                        // Pull from a step's INPUT pin to its desired new predecessor.
                        if (hit && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
                        {
                            v.panning = false;
                            v.selected = n;
                            if (n.kind != Kind::Event && mouse.x < x + em && std::abs(mouse.y-mid) < em) v.wire = n;
                        }
                        const bool target = hit && insertion(rules,v.wire,n) >= 0;
                        if (target) drop = n;
                        d->AddRectFilled(a,b,ImGui::GetColorU32(ImGuiCol_WindowBg),5);
                        const bool stop = order+1 == t.visited && t.status != Status::Complete;
                        const ImU32 border = target || same(n,v.selected) ? IM_COL32_WHITE : stop ? IM_COL32(255,130,75,255) :
                                             order < t.visited ? IM_COL32(105,220,150,255) : accent;
                        d->AddRect(a,b,border,5,target || same(n,v.selected) || order < t.visited ? 3.f : 1.f);
                        d->PushClipRect(a,b,true);
                        d->AddText({x+em,y+3},accent,title(n.kind));
                        d->AddText({x+em,y+em+5},ImGui::GetColorU32(ImGuiCol_Text),data[n.kind==Kind::Event ? "event" : "type"].string_value().c_str());
                        d->PopClipRect();
                        if (n.kind != Kind::Event) d->AddCircleFilled({x+3,mid},4,accent);
                        if (same(n,v.wire)) d->AddLine({x,mid},mouse,accent,2);
                        if (!order && debug) d->AddText({x,b.y+2},ImGui::GetColorU32(ImGuiCol_Text),statusText(t.status));
                    }
                    x += w + gap; ++order;
                };
                node({r,Kind::Event,0},rule["on"]);
                for (Kind k : {Kind::Condition,Kind::Action})
                    for (int i = 0; i < count(rule,k); ++i) node({r,k,i},rule[key(k)][i]);
            }
            d->PopClipRect();
            if (!ImGui::IsMouseDown(ImGuiMouseButton_Left) && v.wire.rule >= 0)
            {
                const Node wire = v.wire;
                v.wire = {};
                int at = insertion(rules,wire,drop);
                if (at >= 0 && reconnect(rules,wire,drop))
                {
                    v.selected = {drop.rule,wire.kind, at - int(drop.rule == wire.rule && at > wire.index)};
                    return true;
                }
            }
            return false;
        }

        bool controls(Json& rules, const Json& presets, View& v)
        {
            if (ImGui::Button("Add event rule"))
            {
                auto list = rules.array_items();
                v.selected = {int(list.size()),Kind::Event,0};
                list.emplace_back(Json::object{{"on",Json::object{{"event","inspect"}}}, {"actions",Json::array{presets["actions"]["set_flag"]}}});
                rules = std::move(list);
                v.pan = {0,-v.selected.rule * ImGui::GetFontSize()*5.f};
                return true;
            }
            if (!valid(rules,v.selected)) return false;
            const Node n = v.selected;
            const auto& rule = rules[n.rule];
            ImGui::SameLine();
            ImGui::BeginDisabled(n.kind == Kind::Action && count(rule,n.kind) == 1);
            const bool remove = ImGui::Button(n.kind == Kind::Event ? "Delete rule" : "Delete step");
            ImGui::EndDisabled();
            if (remove)
            {
                if (n.kind == Kind::Event)
                {
                    auto list = rules.array_items(); list.erase(list.begin()+n.rule); rules = std::move(list);
                    v.selected = {};
                }
                else
                {
                    auto steps = rule[key(n.kind)].array_items(); steps.erase(steps.begin()+n.index);
                    setSteps(rules,n,std::move(steps)); v.selected = {n.rule,Kind::Event,0};
                }
                return true;
            }
            const bool event = n.kind == Kind::Event;
            const int length = event ? int(rules.array_items().size()) : count(rule,n.kind);
            const int index = event ? n.rule : n.index;
            for (int dir : {-1,1})
            {
                const int other = index + dir;
                ImGui::SameLine(); ImGui::BeginDisabled(other < 0 || other >= length);
                const bool move = ImGui::Button(dir < 0 ? "Earlier" : "Later"); ImGui::EndDisabled();
                if (move)
                {
                    auto list = event ? rules.array_items() : rule[key(n.kind)].array_items();
                    std::swap(list[index],list[other]);
                    if (event) { rules = std::move(list); v.selected.rule = other; }
                    else { setSteps(rules,n,std::move(list)); v.selected.index = other; }
                    return true;
                }
            }
            for (Kind k : {Kind::Condition,Kind::Action})
            {
                Json added;
                ImGui::PushID(key(k));
                const bool add = pickStep(k == Kind::Condition ? "Condition" : "Action",presets[key(k)],added);
                ImGui::PopID();
                if (add)
                {
                    auto steps = rule[key(k)].array_items(); v.selected = {n.rule,k,int(steps.size())}; steps.push_back(std::move(added));
                    setSteps(rules,v.selected,std::move(steps)); return true;
                }
            }
            ImGui::Text("Rule %d / %s parameters",n.rule+1,title(n.kind));
            Json data = n.kind == Kind::Event ? rule["on"] : rule[key(n.kind)][n.index];
            ImGui::PushID(n.rule); ImGui::PushID(int(n.kind)); ImGui::PushID(n.index);
            const bool changed = n.kind == Kind::Event ? editSelector(data) : editArguments(data);
            ImGui::PopID(); ImGui::PopID(); ImGui::PopID();
            if (changed)
            {
                if (n.kind == Kind::Event)
                {
                    auto list = rules.array_items(); put(list[n.rule],"on",std::move(data)); rules = std::move(list);
                }
                else
                {
                    auto steps = rule[key(n.kind)].array_items(); steps[n.index] = std::move(data); setSteps(rules,n,std::move(steps));
                }
            }
            return changed;
        }
    }

    bool editor(Json& rules, const Json& presets)
    {
        static View view;
        if (ImGui::Button("Behavior graph..."))
        {
            view = View{};
            if (!rules.array_items().empty()) view.selected = {0,Kind::Event,0};
            ImGui::OpenPopup("Behavior graph");
        }
        if (!ImGui::IsPopupOpen("Behavior graph")) return false;
        const ImVec2 avail = ImGui::GetMainViewport()->WorkSize;
        ImGui::SetNextWindowSize({std::min(850.f,avail.x*.94f),std::min(640.f,avail.y*.91f)}, ImGuiCond_Appearing);
        if (!ImGui::BeginPopup("Behavior graph", ImGuiWindowFlags_NoSavedSettings)) return false;
        ImGui::TextUnformatted("Behavior graph"); ImGui::SameLine();
        if (ImGui::Button("Close")) ImGui::CloseCurrentPopup();
        ImGui::SameLine(); ImGui::Checkbox("Debug event",&view.debugging);
        ImGui::SameLine(); if (ImGui::Button("Reset view")) view.pan = {};
        if (view.debugging) probeFields(view);
        ImGui::TextWrapped("Select a node; drag the background to pan. Drag a step's left pin onto its new predecessor to reconnect, including across rules.");
        bool changed = canvas(rules,view);
        if (!changed) changed = controls(rules,presets,view);
        if (changed) view.editError = BehaviorRegistry::instance().validate(rules);
        if (!view.editError.empty()) ImGui::TextWrapped("Rejected edit: %s", view.editError.c_str());
        ImGui::EndPopup();
        return changed;
    }
}
