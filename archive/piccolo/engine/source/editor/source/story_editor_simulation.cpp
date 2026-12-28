#include "story_editor_studio.h"
#include "story_editor_widgets.h"
#include "editor/include/editor_widgets.h"
#include <algorithm>
#include <map>
#include <set>

namespace Piccolo
{
    using namespace ImGui;
    using namespace StoryWidgets;
    using StoryDetail::day;
    using StoryDetail::formatTime;
    using StoryDetail::parseTime;
    using StoryDetail::RoutineTime;
    using StoryDetail::startTime;

    void StoryEditor::Studio::dayOverview(int date,int minute)
    {
        if (previewDirty || !previewError.empty())
        {
            TextWrapped("请先完成编辑并通过校验。%s",previewError.c_str());
            return;
        }
        const auto midnight=std::int64_t(date)*day;
        const auto start=startTime(root);
        const int earliest=int(std::clamp<std::int64_t>(start-midnight,0,day));
        if (earliest==day) {TextDisabled("所选日期早于开局。");return;}
        if (Button(simulate?"暂停模拟":"模拟一天")) {simulate=!simulate;if (simulate) minute=earliest;}
        SameLine();SetNextItemWidth(std::max(100.f,GetContentRegionAvail().x-135));
        minute=std::max(earliest,minute);
        if (simulate)
        {
            simulationCursor+=GetIO().DeltaTime*60.f;
            const int advance=int(simulationCursor);simulationCursor-=advance;
            minute=std::min(day-1,minute+advance);
            if (minute==day-1) simulate=false;
        }
        if (SliderInt("##全球分钟",&minute,earliest,day-1,"",ImGuiSliderFlags_NoInput)) simulate=false;
        previewTime=formatTime(midnight+minute);
        SameLine();TextUnformatted(previewTime.c_str()+11);
        if (simulationDate!=date || simulationRevision!=draftRevision || minute<simulationMinute)
        {
            Json data=root;put(data,"states",states);
            if (!simulation.load(data,previewError)) return;
            simulationDate=date;simulationRevision=draftRevision;
            simulationMinute=earliest;
            const auto delta=midnight+earliest-parseTime(simulation.dateTime());
            if (delta>std::numeric_limits<int>::max()) {TextDisabled("日期跨度过大");simulationDate=-1;return;}
            if (delta>0 && !simulation.advance(int(delta))) {TextDisabled("正在演出，请先试演草稿");simulationDate=-1;return;}
        }
        if (minute>simulationMinute && !simulation.advance(minute-simulationMinute))
        {
            TextDisabled("演出暂停了模拟，请先试演草稿。");simulate=false;return;
        }
        simulationMinute=minute;
        const auto& locations=root["locations"];
        const auto& sky=root["climate"][simulation.weather()]["label"].string_value();
        TextWrapped("%s · %s · 按当前任务和天气显示排班，不代表实际走位。点击人物编辑。",
                    simulation.state().c_str(),sky.empty()?simulation.weather().c_str():sky.c_str());
        const float rowHeight=GetFrameHeight()+5;
        const float labelWidth=std::min(GetContentRegionAvail().x*.35f,190.f);
        const float width=std::max(50.f,GetContentRegionAvail().x-labelWidth-8);
        const auto origin=GetCursorScreenPos();
        auto* draw=GetWindowDrawList();
        for (int h=0;h<24;h+=4)
            draw->AddText({origin.x+labelWidth+width*h/24,origin.y},EditorWidgets::muted,(std::to_string(h)+":00").c_str());
        Dummy({0,GetTextLineHeight()});
        std::map<String,std::vector<String>> occupancy;
        int issues=0;
        for (const auto& [id,resident]:residents())
        {
            Scope line(id.c_str());
            const auto& current=simulation.routineAt(id,previewTime);
            const auto& point=current["location"].string_value();
            if (!point.empty()) occupancy[point].push_back(id);
            const auto p=GetCursorScreenPos();
            const auto x=[&](int min){return p.x+labelWidth+width*min/day;};
            const bool chosen=InvisibleButton("##row",{labelWidth+width,rowHeight});
            const bool hover=IsItemHovered();
            draw->AddRectFilled(p,GetItemRectMax(),GetColorU32(hover?ImGuiCol_HeaderHovered:ImGuiCol_FrameBg),4);
            const auto& list=resident["routine"].array_items();
            int active=0;
            for (auto it=list.rbegin();it!=list.rend();++it)
            {
                RoutineTime when(*it);
                if (!simulation.matchesAt((*it)["when"],midnight+minute)) continue;
                if (when.contains(date,minute)) ++active;
                const auto bar=[&](int a,int b){
                    if (a>=b) return;
                    const auto color=(*it)["id"]==current["id"] ? EditorWidgets::accent : EditorWidgets::blue;
                    draw->AddRectFilled({x(a),p.y+4},{x(b),p.y+rowHeight-4},color,2);
                    if (x(b)-x(a)>55)
                    {
                        draw->PushClipRect({x(a),p.y},{x(b),p.y+rowHeight},true);
                        draw->AddText({x(a)+3,p.y+6},IM_COL32(15,32,44,255),description(*it).c_str());
                        draw->PopClipRect();
                    }
                };
                if (when.startsOn(date)) bar(when.start,when.end>when.start?when.end:day);
                if (when.end<=when.start && when.startsOn(date-1)) bar(0,when.end);
            }
            draw->PushClipRect(p,{p.x+labelWidth-3,p.y+rowHeight},true);
            draw->AddText({p.x+4,p.y+6},active>1?EditorWidgets::warm:GetColorU32(ImGuiCol_Text),description(resident).c_str());
            draw->PopClipRect();
            draw->AddLine({x(minute),p.y},{x(minute),p.y+rowHeight},IM_COL32(255,96,77,255),2);
            if (hover) SetTooltip("%s · %s · %s",id.c_str(),current.is_null()?"自由漫步":description(current).c_str(),
                                  point.empty()?current["place"].string_value().c_str():description(locations[point]).c_str());
            if (chosen)
            {
                actor=id;slot=-1;overview=simulate=allRoutines=false;
                if (GetMousePos().x>=x(0)) previewTime=formatTime(midnight+std::clamp(int((GetMousePos().x-x(0))*day/width),earliest,day-1));
                return;
            }
            if (active>1) {++issues;TextWrapped("%s 同时命中 %d 条安排，按优先级执行 %s",id.c_str(),active,description(current).c_str());}
        }
        SeparatorText("当前时刻 · 地点占用");
        for (const auto& [key,persons]:occupancy)
        {
            const int capacity=locations[key]["capacity"].int_value();
            const bool conflict=capacity>0 && persons.size()>size_t(capacity);
            if (conflict) ++issues;
            String text=description(locations[key])+(conflict?" · 超出容量：":"：");
            for (const auto& id:persons) text+=id+"  ";
            TextColored(ColorConvertU32ToFloat4(conflict ? EditorWidgets::warm : EditorWidgets::accent),"%s",text.c_str());
        }
        if (!issues) TextDisabled("当前时刻没有排班冲突。");
        return;
    }
}
