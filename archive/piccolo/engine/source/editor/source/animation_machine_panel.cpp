#include "animation_machine_panel.h"
#include "editor/include/editor_widgets.h"
#include "runtime/function/framework/component/animation/animation_component.h"
#include <algorithm>
#include <cfloat>
#include <misc/cpp/imgui_stdlib.h>

namespace Piccolo
{
    namespace
    {
        using namespace ImGui;
        using namespace EditorWidgets;

        bool statePicker(const char* label, const AnimationMachine& machine, int& value, int exclude = -1)
        {
            bool changed = false;
            if (BeginCombo(label, machine.states[value].name.c_str()))
            {
                for (int i = 0; i < int(machine.states.size()); ++i)
                {
                    if (i == exclude) continue;
                    PushID(i);
                    if (Selectable(machine.states[i].name.c_str(), i == value)) { value = i; changed = true; }
                    PopID();
                }
                EndCombo();
            }
            return changed;
        }

        int stateGraph(const AnimationComponent& animation)
        {
            const auto& machine = animation.resource().state_machine;
            const int count = int(machine.states.size());
            auto* storage = GetStateStorage();
            const auto key = GetID("Selected state");
            int selected = std::clamp(storage->GetInt(key, machine.entry), 0, count - 1);
            const float row = GetFrameHeightWithSpacing() + 5;
            BeginChild("##states", {0, row * std::min(5, count) + 12}, ImGuiChildFlags_Borders);
            const auto origin = GetCursorScreenPos();
            const float width = GetContentRegionAvail().x;
            auto* draw = GetWindowDrawList();
            for (const auto& edge : machine.transitions)
            {
                const bool active = animation.previousState() == edge.from && animation.currentState() == edge.to;
                const bool forward = edge.from < edge.to;
                const auto ink = active ? accent : forward ? blue : warm;
                const float sign = forward ? 1.f : -1.f;
                const float x = origin.x + width * (forward ? .78f : .22f);
                const float end = x + sign * width * std::min(.21f, .09f + .025f * std::abs(edge.from - edge.to));
                const float y1 = origin.y + edge.from * row + GetFrameHeight() * .5f;
                const float y2 = origin.y + edge.to * row + GetFrameHeight() * .5f;
                draw->AddBezierCubic({x,y1}, {end,y1}, {end,y2}, {x,y2}, ink, active ? 3.f : 1.5f);
                draw->AddTriangleFilled({x,y2}, {x+sign*6,y2-3}, {x+sign*6,y2+3}, ink);
            }
            for (int i = 0; i < count; ++i)
            {
                PushID(i);
                SetCursorScreenPos({origin.x + width * .22f, origin.y + row * i});
                const bool current = animation.currentState() == i;
                PushStyleColor(ImGuiCol_Button, current ? IM_COL32(30, 103, 92, 255) : IM_COL32(50, 66, 87, 255));
                if (Button(machine.states[i].name.c_str(), {width * .56f, GetFrameHeight()}))
                    storage->SetInt(key, selected = i);
                if (i == selected) draw->AddRect(GetItemRectMin(), GetItemRectMax(), accent, 3, 1.5f);
                SetItemTooltip("Layer %d%s%s", machine.states[i].layer, i == machine.entry ? " / Entry" : "", current ? " / Playing" : "");
                PopStyleColor();
                PopID();
            }
            EndChild();
            return selected;
        }

        AnimationMachine defaults(int count, bool locomotion)
        {
            AnimationMachine machine;
            const char* names[] = {"Idle", "Walk", "Run"};
            for (int i = 0; i < count; ++i)
            {
                machine.states.push_back({locomotion ? names[i] : "Layer " + std::to_string(i), i});
                if (i == 0) continue;
                const auto parameter = locomotion ? "gait" : "active";
                machine.transitions.push_back({i-1, i, parameter, ">=", i-.5f, .15f});
                machine.transitions.push_back({i, i-1, parameter, "<", i-.5f, .15f});
            }
            return machine;
        }
    }

    std::optional<AnimationEdit::Machine> drawAnimationMachine(AnimationComponent& animation)
    {
        using namespace ImGui;
        using Edit = AnimationEdit::Machine;
        const auto& machine = animation.resource().state_machine;
        if (!CollapsingHeader("State machine", ImGuiTreeNodeFlags_DefaultOpen)) return {};
        const int layers = int(animation.layers().size());
        if (!animation.machineEnabled())
        {
            if (Button("Create state machine")) return Edit {machine, defaults(layers, animation.locomotionEnabled())};
            SetItemTooltip("Create one state per layer and editable forward / return transitions");
            return {};
        }
        if (Button("Return to layer blend")) return Edit {machine, {}};
        SetItemTooltip("Remove the state machine. Undo restores its states and transitions.");
        const int count = int(machine.states.size());
        const int current = animation.currentState();
        TextWrapped("Playing: %s   /   %.2f s", machine.states[current].name.c_str(), animation.parameter("time"));
        if (animation.previousState() >= 0)
            ProgressBar(animation.transitionProgress(), {-1, 0}, "Crossfade");
        if (animation.soloLayer() >= 0) TextDisabled("Solo: transitions suspended");
        if (!animation.locomotionEnabled())
        {
            float gait = animation.gait();
            if (SliderFloat("Gait", &gait, 0, 2)) animation.previewGait(gait);
        }
        for (const auto& [name, value] : animation.parameters())
        {
            float next = value;
            PushID(name.c_str());
            if (DragFloat("##parameter", &next, .02f)) animation.setParameter(name, next);
            SameLine(); TextUnformatted(name.c_str());
            PopID();
        }
        const int selected = stateGraph(animation);
        const auto& state = machine.states[selected];
        int entry = machine.entry;
        if (statePicker("Entry", machine, entry))
        {
            auto next = machine; next.entry = entry;
            return Edit {machine, std::move(next)};
        }
        if (Button("Add state"))
        {
            auto next = machine;
            int suffix = count;
            std::string name;
            do { name = "State " + std::to_string(++suffix); }
            while (std::any_of(machine.states.begin(), machine.states.end(), [&](const auto& s){return s.name == name;}));
            next.states.push_back({name, state.layer});
            GetStateStorage()->SetInt(GetID("Selected state"), count);
            return Edit {machine, std::move(next)};
        }
        SameLine(); BeginDisabled(count == 1);
        const bool remove = Button("Remove state");
        SetItemTooltip("Also removes all transitions into and out of this state");
        EndDisabled();
        if (remove)
        {
            auto next = machine;
            next.states.erase(next.states.begin() + selected);
            auto& edges = next.transitions;
            edges.erase(std::remove_if(edges.begin(), edges.end(), [=](const auto& edge) {
                return edge.from == selected || edge.to == selected;
            }), edges.end());
            for (auto& edge : edges) { edge.from -= edge.from > selected; edge.to -= edge.to > selected; }
            next.entry = next.entry == selected ? 0 : next.entry - int(next.entry > selected);
            return Edit {machine, std::move(next)};
        }
        std::string name = state.name;
        int layer = state.layer;
        bool edit = InputText("Name", &name);
        BeginDisabled(layers < 2);
        edit |= DragInt("Layer", &layer, .1f, 0, layers-1, "%d", ImGuiSliderFlags_AlwaysClamp);
        EndDisabled();
        if (edit)
        {
            auto next = machine;
            next.states[selected] = {std::move(name), layer};
            return Edit {machine, std::move(next)};
        }
        TextWrapped("%s", animation.resource().blend_state.blend_clip_file_path[layer].c_str());
        SeparatorText("Outgoing transitions");
        BeginDisabled(count < 2);
        const bool add = Button("Add transition");
        EndDisabled();
        if (add)
        {
            auto next = machine;
            next.transitions.push_back({selected, (selected + 1) % count});
            return Edit {machine, std::move(next)};
        }
        int previous = -1;
        for (int i = 0; i < int(machine.transitions.size()); ++i)
        {
            const auto& original = machine.transitions[i];
            if (original.from != selected) continue;
            PushID(i);
            auto edge = original;
            bool changed = statePicker("To", machine, edge.to, selected);
            changed |= InputText("Parameter", &edge.parameter);
            SetItemTooltip("gait: 0..2, grounded: 0/1, time: seconds in state. Other names use runtime float parameters.");
            SetNextItemWidth(65);
            if (BeginCombo("##comparison", edge.comparison.c_str()))
            {
                for (auto op : {"<", "<=", ">", ">=", "==", "!="})
                    if (Selectable(op, edge.comparison == op)) { edge.comparison = op; changed = true; }
                EndCombo();
            }
            SameLine(); SetNextItemWidth(-1);
            changed |= DragFloat("##threshold", &edge.threshold, .01f, 0, 0, "Threshold  %.3f");
            changed |= DragFloat("Blend (s)", &edge.blend_seconds, .01f, 0, FLT_MAX, "%.3f", ImGuiSliderFlags_AlwaysClamp);
            TextDisabled("Current: %.3f", animation.parameter(edge.parameter));
            const bool erase = SmallButton("Remove transition");
            SameLine(); BeginDisabled(previous < 0);
            const bool earlier = SmallButton("Earlier");
            EndDisabled(); PopID();
            if (changed || erase || earlier)
            {
                auto next = machine;
                if (erase) next.transitions.erase(next.transitions.begin() + i);
                else if (earlier) std::swap(next.transitions[previous], next.transitions[i]);
                else next.transitions[i] = std::move(edge);
                return Edit {machine, std::move(next)};
            }
            previous = i;
            Separator();
        }
        return {};
    }
}
