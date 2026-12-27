#include "game_controls.h"
#include <GLFW/glfw3.h>
#include <imgui_internal.h>
#include "runtime/core/meta/json.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/input/input_system.h"
#include <algorithm>
#include <fstream>
#include <unordered_map>
#include <map>
#include <vector>

namespace Narusaka::Controls
{
    namespace
    {
        constexpr unsigned bit(Mode m) { return 1u << unsigned(m); }
        constexpr auto title=bit(Mode::Title), world=bit(Mode::World), home=bit(Mode::Home), story=bit(Mode::Story),
            quick=bit(Mode::Quick), map=bit(Mode::Map), journal=bit(Mode::Journal), room=bit(Mode::Room), catalog=bit(Mode::Catalog),
            placement=bit(Mode::Placement), sizing=bit(Mode::Sizing), building=bit(Mode::Building)|sizing, decor=bit(Mode::Decor)|placement|building,
            inventory=bit(Mode::Inventory), explore=world|home, design=decor|catalog;
        unsigned mode=world;
        bool pad=false, sony=false, pendingBag=false;
        // ---- Data-driven layer: asset/ui/input-bindings.json ----
        // A row names a semantic Action and the key / mouse button / wheel / pad button that triggers it in a set of modes.
        struct Semantic
        {
            Action action=Action::None; unsigned modes=0; int key=GLFW_KEY_UNKNOWN; int mouse=-1; int wheel=0;
            ImGuiKey button=ImGuiKey_None, modifier=ImGuiKey_None;
            int local=-1;
            std::string id,zh,en,cap;
        };
        std::vector<Semantic> semantics;
        float padStickRepeat=.35f, padDirectionRepeat=.4f;
        Axes axes;
        std::map<ImGuiKey,float> repeatAt;
        bool english() { return Text::locale()!="zh-CN"; }
        int glfwKey(std::string_view name)
        {
            if (name.size()==1 && ((name[0]>='A' && name[0]<='Z') || (name[0]>='0' && name[0]<='9') || name=="-" || name=="=")) return name[0];
            static const std::unordered_map<std::string_view,int> keys={
                {"Enter",GLFW_KEY_ENTER},{"Esc",GLFW_KEY_ESCAPE},{"Shift",GLFW_KEY_LEFT_SHIFT},{"F1",GLFW_KEY_F1},
                {"PgUp",GLFW_KEY_PAGE_UP},{"PgDn",GLFW_KEY_PAGE_DOWN},{"Space",GLFW_KEY_SPACE},{"Backspace",GLFW_KEY_BACKSPACE},
                {"Up",GLFW_KEY_UP},{"Down",GLFW_KEY_DOWN},{"Left",GLFW_KEY_LEFT},{"Right",GLFW_KEY_RIGHT},{"Tab",GLFW_KEY_TAB}
            };
            const auto it=keys.find(name); return it==keys.end()?GLFW_KEY_UNKNOWN:it->second;
        }
        ImGuiKey padKey(std::string_view name)
        {
            static const std::unordered_map<std::string_view,ImGuiKey> pads={
                {"A",ImGuiKey_GamepadFaceDown},{"B",ImGuiKey_GamepadFaceRight},{"X",ImGuiKey_GamepadFaceLeft},{"Y",ImGuiKey_GamepadFaceUp},
                {"Start",ImGuiKey_GamepadStart},{"Back",ImGuiKey_GamepadBack},{"L1",ImGuiKey_GamepadL1},{"R1",ImGuiKey_GamepadR1},
                {"L2",ImGuiKey_GamepadL2},{"R2",ImGuiKey_GamepadR2},{"L3",ImGuiKey_GamepadL3},{"R3",ImGuiKey_GamepadR3},
                {"DpadUp",ImGuiKey_GamepadDpadUp},{"DpadDown",ImGuiKey_GamepadDpadDown},{"DpadLeft",ImGuiKey_GamepadDpadLeft},{"DpadRight",ImGuiKey_GamepadDpadRight},
                {"LStickUp",ImGuiKey_GamepadLStickUp},{"LStickDown",ImGuiKey_GamepadLStickDown},{"LStickLeft",ImGuiKey_GamepadLStickLeft},{"LStickRight",ImGuiKey_GamepadLStickRight}
            };
            const auto it=pads.find(name); return it==pads.end()?ImGuiKey_None:it->second;
        }
        Action actionOf(std::string_view name)
        {
            static const std::unordered_map<std::string_view,Action> actions={
                {"Interact",Action::Interact},{"Confirm",Action::Confirm},{"Cancel",Action::Cancel},{"Menu",Action::Menu},{"More",Action::More},
                {"UseHeld",Action::UseHeld},{"PreviousSlot",Action::PreviousSlot},{"NextSlot",Action::NextSlot},{"CycleTarget",Action::CycleTarget},
                {"Inventory",Action::Inventory},{"Journal",Action::Journal},{"Map",Action::Map},{"Guide",Action::Guide},{"Materials",Action::Materials},
                {"Furniture",Action::Furniture},{"Plan",Action::Plan},{"Sprint",Action::Sprint},{"Up",Action::Up},{"Down",Action::Down},
                {"Save",Action::Save},{"Load",Action::Load},{"Resume",Action::Resume},{"Restart",Action::Restart},{"Trade",Action::Trade},
                {"ToggleHelp",Action::ToggleHelp},
                {"Talk",Action::Talk},{"Left",Action::Left},{"Right",Action::Right},{"Local",Action::Local},
            };
            const auto it=actions.find(name); return it==actions.end()?Action::None:it->second;
        }
        unsigned modeMask(std::string_view list)
        {
            static const std::unordered_map<std::string_view,unsigned> masks={
                {"title",title},{"world",world},{"home",home},{"quick",quick},{"map",map},{"story",story},{"journal",journal},{"room",room},
                {"plan",bit(Mode::Plan)},{"decor",decor},{"idle",bit(Mode::Decor)},{"catalog",catalog},{"inventory",inventory},{"explore",explore},{"design",design},
                {"building",building},{"placement",placement},{"sizing",sizing},{"*",~0u},{"panel",~(title|explore|map)},{"grid",room|design|inventory|bit(Mode::Plan)}
            };
            unsigned result=0;
            while (!list.empty())
            {
                const auto end=list.find(',');
                auto token=list.substr(0,end);
                if (token.empty()) return 0;
                const bool exclude=token.front()=='!';
                if (exclude) token.remove_prefix(1);
                auto it=masks.find(token);
                if (it==masks.end()) return 0;
                result|=exclude?~it->second:it->second;
                if (end==list.npos) break;
                list.remove_prefix(end+1);
            }
            return result;
        }
        std::string_view name(ImGuiKey key)
        {
            constexpr const char* generic[]={"Start","Back","X","B","Y","A","左","右","上","下","LB","RB","LT","RT","L3","R3"};
            constexpr const char* playstation[]={"Options","Create","方块","圆圈","三角","叉","左","右","上","下","L1","R1","L2","R2","L3","R3"};
            if (key>=ImGuiKey_GamepadLStickLeft) return "左摇杆";
            return (sony?playstation:generic)[key-ImGuiKey_GamepadStart];
        }
        std::string_view actionToken(std::string_view token)
        {
            constexpr std::pair<std::string_view,std::string_view> actions[]={
                {"start","Enter"},{"confirm","E"},{"cancel","Esc"},{"move","WASD"},{"look","鼠标"},
                {"menu","Q"},{"run","Shift"},{"pages","PgUp/PgDn"},{"paint","空格"},
                {"bag","B"},{"directions","方向键"},{"next","Tab"},{"slots","1-3"},{"vertical","上下"},
                {"actions","右键"},{"useHeld","左键"}
            };
            for (const auto& [action,key]:actions) if (token==action) return key;
            return token;
        }
        bool known(std::string_view token)
        {
            if (token.size()==1 && token[0]>='A' && token[0]<='Z') return true;
            for (auto key:{"WASD","方向键","上下","左右","鼠标","滚轮","1-3","1-8","Backspace","PgUp/PgDn","左键","右键","Tab","Esc","Enter","Shift","空格","上","下","左","右","PgUp","PgDn"})
                if (token==key) return true;
            return false;
        }
        std::string_view label(std::string_view token)
        {
            if (token=="WASD") return "左摇杆";
            if ((mode&explore) && (token=="滚轮" || token=="1-8")) return sony?"L1/R1":"LB/RB";
            if (token=="方向键") return "十字键";
            if (token=="上下" || token=="1-3") return "十字键上下";
            if (token=="左右" || token=="1-8" || token=="滚轮") return "十字键左右";
            if (token=="Backspace") token="Esc";
            if (token=="鼠标") return "右摇杆";
            if (token=="Enter" && !(mode&(title|design))) token="E";
            for (const auto& row:semantics)
                if ((row.modes&mode) && row.button!=ImGuiKey_None && (row.cap==token ||
                    (token=="左键" && row.action==Action::UseHeld) || (token=="右键" && row.action==Action::More) ||
                    (row.local>=0 && row.local==glfwKey(token)))) return name(row.button);
            return token;
        }
    }

    bool loadBindings(const std::filesystem::path& assetFolder)
    {
        std::ifstream in(assetFolder/"ui"/"input-bindings.json");
        if (!in) return false;
        const std::string text((std::istreambuf_iterator<char>(in)),std::istreambuf_iterator<char>());
        std::string error;
        const Json data=Json::parse(text,error);
        if (!error.empty() || !data["bindings"].is_array()) return false;
        std::vector<Semantic> parsed;
        ImGuiKey chordModifier=ImGuiKey_None;
        for (const auto& row:data["bindings"].array_items())
        {
            Semantic entry;
            entry.action=actionOf(row["action"].string_value());
            entry.id=row["id"].string_value();
            entry.modes=modeMask(row["modes"].string_value());
            entry.cap=row["key"].string_value();
            entry.key=glfwKey(entry.cap);
            if (row["mouse"].string_value()=="left") entry.mouse=GLFW_MOUSE_BUTTON_LEFT;
            if (row["mouse"].string_value()=="right") entry.mouse=GLFW_MOUSE_BUTTON_RIGHT;
            if (row["wheel"].string_value()=="up") entry.wheel=1;
            if (row["wheel"].string_value()=="down") entry.wheel=-1;
            entry.button=padKey(row["pad"].string_value());
            entry.modifier=padKey(row["modifier"].string_value());
            if (row["modifier"].is_string())
            {
                if (!entry.modifier || entry.modifier==entry.button || !entry.button || entry.modes!=sizing ||
                    (chordModifier && chordModifier!=entry.modifier)) return false;
                chordModifier=entry.modifier;
            }
            entry.local=row["local"].is_string()?glfwKey(row["local"].string_value()):entry.key;
            entry.zh=row["zh"].string_value(); entry.en=row["en"].string_value();
            if (entry.action==Action::None || !entry.modes || entry.id.empty() ||
                (entry.action==Action::Local && entry.local<0) || (row["key"].is_string() && entry.key<0) ||
                (row["pad"].is_string() && entry.button==ImGuiKey_None) ||
                (entry.key<0 && entry.mouse<0 && !entry.wheel && entry.button==ImGuiKey_None)) return false;
            for (const auto& old:parsed)
                if (old.id==entry.id || ((old.modes&entry.modes) && ((entry.key>=0 && old.key==entry.key) ||
                    (entry.mouse>=0 && old.mouse==entry.mouse) || (entry.wheel && old.wheel==entry.wheel) ||
                    (entry.button!=ImGuiKey_None && old.button==entry.button && old.modifier==entry.modifier)))) return false;
            parsed.push_back(std::move(entry));
        }
        if (parsed.empty()) return false;
        if (chordModifier && std::none_of(parsed.begin(),parsed.end(),[&](const Semantic& row) {
            return (row.modes&sizing) && !row.modifier && row.button==chordModifier;
        })) return false;
        const auto& analog=data["axes"];
        const float threshold=float(analog["deadzone"].number_value()), speed=float(analog["turnSpeed"].number_value());
        if (threshold<0 || threshold>=1 || speed<=0) return false;
        axes={threshold,speed};
        repeatAt.clear(); pendingBag=false;
        if (const auto& repeat=data["repeat"]; repeat.is_object())
        {
            const auto& keyboard=repeat["keyboard"];
            if (keyboard.is_array() && keyboard.array_items().size()==2 && keyboard[0].number_value()>0 && keyboard[1].number_value()>0)
                if (const auto& input=Piccolo::g_runtime_global_context.m_input_system)
                    input->setRepeat(float(keyboard[0].number_value()),float(keyboard[1].number_value()));
            padStickRepeat=repeat["padStick"].number_value()>0?float(repeat["padStick"].number_value()):padStickRepeat;
            padDirectionRepeat=repeat["padDirection"].number_value()>0?float(repeat["padDirection"].number_value()):padDirectionRepeat;
        }
        semantics=std::move(parsed);
        return true;
    }

    void drawShortcuts(Mode context,bool& open,float x,float y,float width,float height,const std::function<bool(Action,int)>& available)
    {
        ImGui::SetNextWindowPos({x+width*.5f,y+height*.5f},ImGuiCond_Always,{.5f,.5f});
        ImGui::SetNextWindowSize({std::min(670.f,width*.94f),std::min(600.f,height*.9f)},ImGuiCond_Always);
        const bool en=english();
        if (ImGui::Begin(en?"Controls  /  F1###game-shortcuts":"操作速查  /  F1###game-shortcuts",&open,ImGuiWindowFlags_NoCollapse|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoDocking))
        {
            if (bit(context)&explore) ImGui::TextUnformatted(en?"WASD / Left stick: move     Mouse / Right stick: look":"WASD / 左摇杆 移动     鼠标 / 右摇杆 观察");
            if (ImGui::BeginTable("bindings",3,ImGuiTableFlags_RowBg|ImGuiTableFlags_ScrollY|ImGuiTableFlags_BordersInnerV,{0,ImGui::GetContentRegionAvail().y-ImGui::GetFrameHeightWithSpacing()}))
            {
                ImGui::TableSetupColumn(en?"Keyboard / mouse":"键鼠");
                ImGui::TableSetupColumn(en?"Controller":"手柄");
                ImGui::TableSetupColumn(en?"Action":"操作");
                ImGui::TableSetupScrollFreeze(0,1); ImGui::TableHeadersRow();
                for (const auto& row:semantics)
                {
                    if (!(row.modes&bit(context)) || (available && !available(row.action,row.local))) continue;
                    
                    const char* cap=row.cap.c_str();
                    if (row.mouse==0) cap=en?"LMB":"左键";
                    if (row.mouse==1) cap=en?"RMB":"右键";
                    if (row.wheel) cap=row.wheel>0?(en?"Wheel up":"滚轮上"):(en?"Wheel down":"滚轮下");
                    ImGui::TableNextRow(); ImGui::TableNextColumn(); ImGui::TextUnformatted(cap);
                    ImGui::TableNextColumn();
                    if (row.button!=ImGuiKey_None)
                    {
                        auto button=Text::key(name(row.button));
                        if (row.modifier)
                        {
                            const auto modifier=Text::key(name(row.modifier));
                            ImGui::Text("%.*s + %.*s",int(modifier.size()),modifier.data(),int(button.size()),button.data());
                        }
                        else ImGui::TextUnformatted(button.data(),button.data()+button.size());
                    }
                    ImGui::TableNextColumn(); ImGui::TextWrapped("%s",(en?row.en:row.zh).c_str());
                }
                ImGui::EndTable();
            }
            if (ImGui::Button(en?"Back  (Esc / F1)":"返回  (Esc / F1)")) open=false;
        }
        ImGui::End();
    }
    void setMode(Mode value) { mode=bit(value); }
    bool usingPad() { return pad; }
    void update(Mode value,bool captured)
    {
        setMode(value);
        auto& ctx=*ImGui::GetCurrentContext();
        const bool connected=ctx.IO.BackendFlags&ImGuiBackendFlags_HasGamepad;
        static bool lastCapture=false;
        static unsigned activeAxes=0;
        if (!connected) { pad=false; activeAxes=0; }
        if (!connected || mode!=sizing || ctx.IO.AppFocusLost) pendingBag=false;
        for (const auto& event:ctx.InputEventsTrail)
        {
            if (event.Type==ImGuiInputEventType_Key)
            {
                const auto& k=event.Key;
                if (event.Source!=ImGuiInputSource_Gamepad) { if (k.Down) pad=false; continue; }
                if (!connected) continue;
                const unsigned axis=1u<<(k.Key-ImGuiKey_GamepadStart);
                if (!k.Down || k.AnalogValue<=.1f) { activeAxes&=~axis; continue; }
                if ((k.Key>=ImGuiKey_GamepadLStickLeft && k.AnalogValue<=axes.deadzone) || (activeAxes&axis)) continue;
                activeAxes|=axis;
                if (!pad)
                {
                    const char* device=glfwGetGamepadName(GLFW_JOYSTICK_1);
                    const std::string_view id=device?device:"";
                    sony=id.find("Sony")!=id.npos || id.find("DualSense")!=id.npos || id.find("DualShock")!=id.npos;
                }
                pad=true;
            }
            else if ((event.Type==ImGuiInputEventType_MouseButton && event.MouseButton.Down) ||
                     event.Type==ImGuiInputEventType_MouseWheel || event.Type==ImGuiInputEventType_Text ||
                     (event.Type==ImGuiInputEventType_MousePos && captured==lastCapture && !ctx.IO.WantSetMousePos &&
                      (ctx.IO.MouseDelta.x!=0 || ctx.IO.MouseDelta.y!=0))) pad=false;
        }
        lastCapture=captured;
    }

    const Axes& analog() { return axes; }
    Request keyboard(Mode context,int key)
    {
        if (key<0) return {};
        if (key==GLFW_KEY_KP_ENTER) key=GLFW_KEY_ENTER;
        if (key==GLFW_KEY_KP_SUBTRACT) key=GLFW_KEY_MINUS;
        if (key==GLFW_KEY_KP_ADD) key=GLFW_KEY_EQUAL;
        for (const auto& row:semantics)
            if (row.key==key && (row.modes&bit(context))) return {row.action,row.local};
        return {};
    }
    Request mouse(Mode context,int button)
    {
        for (const auto& row:semantics) if (row.mouse==button && (row.modes&bit(context))) return {row.action};
        return {};
    }
    Request wheel(Mode context,double delta)
    {
        if (delta!=0) for (const auto& row:semantics)
            if (row.wheel==(delta>0?1:-1) && (row.modes&bit(context))) return {row.action};
        return {};
    }
    Request gamepad(Mode context)
    {
        const unsigned mode=bit(context);
        // A modifier tap opens its own panel only if no chord consumed it.
        ImGuiKey modifier=ImGuiKey_None;
        if (mode==sizing)
        {
            for (const auto& row:semantics) if (row.modifier)
            {
                modifier=row.modifier;
                if (ImGui::IsKeyPressed(modifier,false)) pendingBag=true;
                if (ImGui::IsKeyDown(modifier) && ImGui::IsKeyPressed(row.button,true))
                {
                    pendingBag=false;
                    return {row.action,row.local};
                }
            }
        }
        else pendingBag=false;
        for (const auto& row:semantics)
        {
            if (!(row.modes&mode) || !row.button || row.modifier) continue;
            if (row.button==modifier)
            {
                if (pendingBag && ImGui::IsKeyReleased(modifier)) {pendingBag=false;return {row.action,row.local};}
                continue;
            }
            if (modifier && ImGui::IsKeyDown(modifier) && row.button>=ImGuiKey_GamepadDpadLeft && row.button<=ImGuiKey_GamepadDpadDown) continue;
            const bool stick=row.button>=ImGuiKey_GamepadLStickLeft;
            const bool direction=row.button>=ImGuiKey_GamepadDpadLeft && row.button<=ImGuiKey_GamepadDpadDown;
            if (stick || direction)
            {
                // Sticks / d-pad repeat while held after a delay (analog threshold for sticks).
                const bool down=stick?ImGui::GetKeyData(row.button)->AnalogValue>axes.deadzone:ImGui::IsKeyDown(row.button);
                if (!down) { repeatAt[row.button]=0; continue; }
                const float now=ImGui::GetTime(), period=stick?padStickRepeat:padDirectionRepeat;
                if (ImGui::IsKeyPressed(row.button,false)) repeatAt[row.button]=now+period;
                else if (now<repeatAt[row.button]) continue;
                else repeatAt[row.button]=now+period*.5f;
            }
            else if (!ImGui::IsKeyPressed(row.button,false)) continue;
            return {row.action,row.action==Action::Sprint?-1:row.local};
        }
        return {};
    }
    std::string hints(std::string_view text,Text::Args args)
    {
        std::string result;
        result.reserve(text.size());
        while (!text.empty())
        {
            const auto start=text.find_first_of("[{");
            if (start==text.npos) break;
            const bool cap=text[start]=='[';
            const auto end=text.find(cap?']':'}',start+1);
            if (end==text.npos) break;
            result.append(text.substr(0,start));
            const auto token=text.substr(start+1,end-start-1);
            bool substituted=false;
            if (!cap) for (const auto& [id,value]:args) if (token==id)
            {
                result.append(value);
                substituted=true;
                break;
            }
            if (!substituted)
            {
                auto key=actionToken(token);
                bool bound=false;
                auto id=token;
                if (token=="confirm" && (mode&explore)) id="interact";
                if (token=="menu" && (mode&(design|bit(Mode::Plan)))) id="workspace";
                if (token=="next" && mode==inventory) id="pane";
                for (const auto& row:semantics) if ((row.modes&mode) && row.id==id)
                {
                    if (pad && row.button!=ImGuiKey_None) {key=name(row.button);bound=true;}
                    else if (!row.cap.empty()) key=row.cap;
                    break;
                }
                const auto slash=key.find('/');
                if (key==token && !known(key) && (slash==key.npos || !known(key.substr(0,slash)) || !known(key.substr(slash+1))))
                    result.append(text.substr(start,end-start+1));
                else
                {
                    if (cap) result+='[';
                    auto append=[&](std::string_view k) {result.append(Text::key(pad && !bound?label(k):k));};
                    if (pad && key=="PgUp/PgDn" && (mode&(journal|story))) result.append(Text::key("十字键左右"));
                    else
                    {
                        append(key.substr(0,slash));
                        if (slash!=key.npos) { result+='/'; append(key.substr(slash+1)); }
                    }
                    if (cap) result+=']';
                }
            }
            text.remove_prefix(end+1);
        }
        result.append(text);
        return result;
    }
}
