#include "story_editor_studio.h"
#include "story_editor_widgets.h"
#include "data_table_form.h"
#include <algorithm>
#include <cmath>

namespace Piccolo
{
    using namespace StoryWidgets;
    using namespace ImGui;

    void StoryEditor::Studio::properties()
    {
        Json draft = root;
        if (!root["schema"].object_items().empty())
        {
            SeparatorText("数据表单");
            drawDataTableForm(draft, schemaTable, schemaId, picker);
        }
        Json ui = root["ui"];
        if (ui.is_object())
        {
            SeparatorText("游戏界面");
            if (CollapsingHeader("面板配色与宽度",ImGuiTreeNodeFlags_DefaultOpen))
            {
                Json colors=ui["colors"], widths=ui["widths"];
                for (const auto& [key,rgba] : ui["colors"].object_items())
                {
                    float v[4];
                    for (int i=0;i<4;++i) v[i]=float(rgba[i].number_value()/255.);
                    if (ColorEdit4(key.c_str(),v))
                    {
                        Array color;
                        for (float f:v) color.emplace_back(int(std::lround(std::clamp(f,0.f,1.f)*255)));
                        put(colors,key,std::move(color));
                    }
                }
                for (const auto& [key,n] : ui["widths"].object_items())
                {
                    int value=n.int_value();
                    if (SliderInt(key.c_str(),&value,200,1600)) put(widths,key,value);
                }
                if (colors!=ui["colors"]) put(ui,"colors",colors);
                if (widths!=ui["widths"]) put(ui,"widths",widths);
            }
            if (CollapsingHeader("手册内容与顺序"))
            {
                auto blocks=ui["journal"].array_items();
                for (size_t i=0;i<blocks.size();++i)
                {
                    Scope row(int(i)+1);
                    if (enabledButton("上移",i>0)) std::swap(blocks[i],blocks[i-1]);
                    SameLine();
                    if (SmallButton("移除")) {blocks.erase(blocks.begin()+i);break;}
                    SameLine();
                    TextUnformatted(ui["text"][blocks[i].string_value()].string_value().c_str());
                }
                for (const auto* key : {"items","quests","clues","relationships"})
                    if (std::find(blocks.begin(),blocks.end(),key)==blocks.end() &&
                        Button(("+ "+ui["text"][key].string_value()+"##"+key).c_str())) blocks.emplace_back(key);
                if (blocks!=ui["journal"].array_items()) put(ui,"journal",std::move(blocks));
            }
            if (CollapsingHeader("界面文字"))
            {
                Json text=ui["text"];
                Scope scope("labels");
                for (const auto& [key,value] : ui["text"].object_items())
                    field(text,key.c_str(),key.c_str(),value.string_value().find('\n')!=String::npos ? 3 : 1);
                if (text!=ui["text"]) put(ui,"text",text);
            }
            if (ui!=root["ui"]) put(draft,"ui",ui);
        }
        else if (root["schema"].is_null()) TextDisabled("当前剧本未定义 schema 或 ui。");
        if (draft!=root) change({},draft);
    }
}
