#include "story_editor_studio.h"
#include "story_editor_widgets.h"
#include "runtime/core/meta/json_format.h"
#include <algorithm>
#include <set>

namespace Piccolo
{
    using namespace StoryWidgets;
    using namespace ImGui;

    void StoryEditor::Studio::editJson(Json& value,const String& identity)
    {
        if (!TreeNode("高级字段 · JSON")) return;
        if (jsonTarget!=identity || IsItemToggledOpen() || Button("从草稿读取"))
        {
            jsonTarget=identity;
            jsonError.clear();
            jsonDraft.clear();
            formatJson(value,jsonDraft);
        }
        multiline("##source",jsonDraft,{-1,225});
        if (Button("应用到草稿"))
        {
            jsonError.clear();
            auto result=Json::parse(jsonDraft,jsonError);
            if (result.is_object()) value=result;
            else if (jsonError.empty()) jsonError="需要 JSON 对象";
        }
        if (!jsonError.empty()) TextWrapped("%s",jsonError.c_str());
        TreePop();
    }

    const StoryEditor::Studio::Object& StoryEditor::Studio::lifeCategories()
    {
        static const Object categories {{"locations","地点锚点"},{"behaviors","行为序列"},{"profiles","角色档案"},
            {"world","世界设置"},{"climate","天气"},{"goods","商品"},{"shops","商店"},{"rules","触发事件"},
            {"conditions","条件模板"},{"effects","效果模板"},{"gestures","动作资源"}};
        return categories;
    }

    void StoryEditor::Studio::life()
    {
        const auto& categories = lifeCategories();
        const auto reset = [&] { lifeId.clear(); lifeNew.clear(); anchorPick.clear(); };
        for (const auto* key : {"locations", "behaviors", "profiles", "rules", "shops"})
        {
            if (GetCursorPosX() > GetStyle().WindowPadding.x && GetContentRegionAvail().x < 6 * GetFontSize()) NewLine();
            if (Selectable(description(categories.at(key)).c_str(), lifeTable == key, 0, {GetFontSize() * 5, GetFrameHeight()}))
            {
                lifeTable = key;
                reset();
            }
            SameLine();
        }
        NewLine();
        if (select("编排类型",lifeTable,categories,false)) reset();
        if (lifeTable == "locations" || lifeTable == "behaviors")
        {
            TextWrapped("%s", lifeTable == "locations" ? "选择一个地点或新增 ID。放置后勾选下一站，往返要在两端都勾选。" :
                        "从上到下执行。要让人物走到日历中的地点，请添加「前往」，目标选「日历选定的地点」。");
        }
        Scope scope(lifeTable.c_str());
        Json table=root[lifeTable],draft=root;
        const bool world=lifeTable=="world";
        bool remove=false;
        if (!world)
        {
            if (!has(table,lifeId)) lifeId=table.object_items().empty()?String():table.object_items().begin()->first;
            if (select("当前资源",lifeId,table.object_items(),false)) anchorPick.clear();
            input("新资源 ID",lifeNew);
            SameLine();
            if (enabledButton("新增",unused(lifeNew,table.object_items())))
            {
                lifeId=lifeNew;lifeNew.clear();anchorPick.clear();
                Json value=Object {{"label",lifeId}};
                if (lifeTable=="locations") {put(value,"position",Array{0,0,0});put(value,"capacity",1);}
                if (lifeTable=="behaviors") put(value,"steps",Array{Object{{"op","wait"},{"seconds",1}}});
                if (lifeTable=="profiles") put(value,"appearance",lifeId);
                if (lifeTable=="goods") put(value,"price",1);
                if (lifeTable=="shops") {put(value,"open","08:00");put(value,"close","19:00");}
                if (lifeTable=="rules") value=Object {{"trigger","talk"},{"once","ever"}};
                if (lifeTable=="conditions" || lifeTable=="effects") value=Object{};
                if (lifeTable=="gestures") value="asset/objects/narusaka/gesture_"+lifeId+".animation_clip.json";
                put(table,lifeId,value);
            }
            if (lifeId.empty()) { TextWrapped("还没有条目。填写一个不重复的 ID，再点「新增」。"); return; }
            if (GetContentRegionAvail().x > GetFontSize() * 8) SameLine();
            remove=SmallButton("删除资源");
            if (!lifeNew.empty() && has(table, lifeNew)) TextWrapped("这个 ID 已经在使用，请换一个。");
        }
        Separator();
        Scope row(lifeId.c_str());
        Json value=world?table:table[lifeId];
        const auto ref=[&](Json& data,const char* key,const char* label,const char* group){
            String id=data[key].string_value();
            if (select(label,id,root[group].object_items())) put(data,key,id.empty()?Json():Json(id));
        };
        const auto number=[&](Json& obj,const char* key,const char* label,double fallback){
            double n=has(obj,key)?obj[key].number_value():fallback;
            if (InputDouble(label,&n,.1,1,"%.3f")) put(obj,key,n);
        };
        const auto integral=[&](Json& obj,const char* key,const char* label,int fallback){
            int n=has(obj,key)?obj[key].int_value():fallback;
            if (InputInt(label,&n)) put(obj,key,n);
        };
        if (!world && lifeTable!="rules" && lifeTable!="conditions" && lifeTable!="effects" && lifeTable!="gestures")
            field(value,"label","名称");
        if (lifeTable=="locations")
        {
            const auto& xyz=value["position"];
            float p[] {float(xyz[0].number_value()),float(xyz[1].number_value()),float(xyz[2].number_value())};
            if (DragFloat3("位置 X Y Z",p,.025f)) put(value,"position",Array{p[0],p[1],p[2]});
            if (Button(anchorPick==lifeId?"取消取点":"在场景放置")) anchorPick=anchorPick.empty()?lifeId:String();
            if (!anchorPick.empty()) TextWrapped("在 Scene 视口单击地面放置，Esc 取消。可拖动上方坐标微调。");
            integral(value,"capacity","人数上限",1);
            SeparatorText("可通行方向 · 勾选从此地出发的下一站");
            auto links=value["links"].array_items();
            for (const auto& [id,place]:table.object_items())
            {
                if (id==lifeId) continue;
                Scope placeId(id.c_str());
                auto it=std::find(links.begin(),links.end(),id);
                bool active=it!=links.end();
                const auto& label = description(place);
                if (Checkbox(label.empty() ? id.c_str() : label.c_str(),&active))
                {
                    if (active) links.emplace_back(id); else links.erase(it);
                    put(value,"links",links);
                }
                SameLine();
                TextDisabled("%s", id.c_str());
            }
        }
        else if (lifeTable=="behaviors")
        {
            bool repeat=value["repeat"].bool_value();
            if (Checkbox("循环执行",&repeat)) put(value,"repeat",repeat);
            auto steps=value["steps"].array_items();
            static const Object commands {{"move","前往"},{"face","朝向"},{"wait","等待"},{"action","动作"},{"say","说话"}};
            for (const auto& [op,title]:commands)
            {
                if (SmallButton(("+ "+title.string_value()).c_str()))
                {
                    Json step=Object {{"op",op}};
                    if (op=="move" || op=="face") put(step,"target","$location");
                    else put(step,"seconds",2);
                    steps.push_back(step);
                }
                SameLine();
            }
            NewLine();
            for (int i=0;i<int(steps.size());++i)
            {
                Scope id(i);
                auto& step=steps[i];const auto op=step["op"].string_value();
                Separator();
                const auto command=commands.find(op);
                Text("%d  %s",i+1,command==commands.end()?op.c_str():description(command->second).c_str());SameLine();
                if (enabledButton("上移",i>0)) {std::swap(steps[i],steps[i-1]);break;}
                SameLine();if (SmallButton("删除")) {steps.erase(steps.begin()+i);break;}
                if (op=="move" || op=="face")
                {
                    auto options=root["locations"].object_items();options["$location"]="日历选定的地点";
                    String target=step["target"].string_value();
                    if (select("目标",target,options,false)) put(step,"target",target);
                }
                else
                {
                    number(step,"seconds","时长（秒）",2);
                    if (op=="action") ref(step,"clip","动作","gestures");
                    if (op=="say") field(step,"text","台词",2);
                }
            }
            if (steps!=value["steps"].array_items()) put(value,"steps",std::move(steps));
        }
        else if (lifeTable=="profiles")
        {
            field(value,"appearance","外观 ID");field(value,"occupation","职业");ref(value,"home","住所","locations");
            integral(value,"affection","初始好感",0);field(value,"description","人物简介",3);
        }
        else if (world)
        {
            ref(value,"weather","开局天气","climate");integral(value,"money","开局余额",0);
            number(value,"sunrise","日出时间",6);number(value,"sunset","日落时间",18.5);
        }
        else if (lifeTable=="climate") {number(value,"sunlight","日照系数",1);number(value,"mist","雾气系数",1);}
        else if (lifeTable=="goods")
        {
            integral(value,"price","价格",1);field(value,"description","说明",3);
            TextWrapped("商品会同时登记在物品图鉴中。删除商品不删除已登记的物品。");
        }
        else if (lifeTable=="shops")
        {
            ref(value,"location","交易地点","locations");field(value,"open","开店时间");field(value,"close","关店时间");
            rules(value,"营业条件",true);
            Json stock=value["stock"];
            for (const auto& [id,item]:root["goods"].object_items())
            {
                Scope product(id.c_str());bool on=has(stock,id);
                if (Checkbox(description(item).c_str(),&on)) put(stock,id,on?Json(1):Json());
                if (on) integral(stock,id.c_str(),"库存",1);
            }
            if (stock!=value["stock"]) put(value,"stock",stock);
        }
        else if (lifeTable=="rules")
        {
            static const Object triggers {{"enter","进入地点"},{"buy","购买商品"},{"talk","主动交谈"},{"time","指定时刻"},{"inspect","调查物件"},{"script","脚本事件"}};
            static const Object frequency {{"ever","仅一次"},{"day","每天一次"},{"always","每次"}};
            String t=value["trigger"].string_value(),once=value["once"].string_value();
            if (select("触发方式",t,triggers,false)) {put(value,"trigger",t);put(value,"target",{});}
            if (t=="script") field(value,"target","事件 ID");
            else if (t=="time" || t=="inspect") field(value,"target",t=="time"?"时间 HH:MM":"交互 ID");
            else ref(value,"target","目标",t=="talk"?"residents":t=="buy"?"goods":"locations");
            if (select("频率",once,frequency,false)) put(value,"once",once);
            rules(value,"触发条件",true);rules(value,"执行效果",false,t=="time");link(value,"next","进入剧情");
        }
        else if (lifeTable=="gestures") {String url=value.string_value();if (input("动作路径",url)) value=url;}
        else
        {
            const bool condition=lifeTable=="conditions";
            const auto key=condition?"when":"effects";
            Json owner=Object {{key,value}};
            rules(owner,condition?"条件组合":"效果组合",condition,true);
            value=owner[key].is_null()?Json(Object{}):owner[key];
        }
        if (value.is_object()) editJson(value,lifeTable+"/"+lifeId);
        if (world) table=value;
        else if (remove) {put(table,lifeId,{});anchorPick.clear();}
        else if (value!=table[lifeId]) put(table,lifeId,value);
        if (table!=root[lifeTable])
        {
            if (lifeTable=="goods" && !remove)
            {
                Json items=root["items"];put(items,lifeId,value["label"]);put(draft,"items",items);
            }
            put(draft,lifeTable,table);change({},draft);
        }
    }
}
