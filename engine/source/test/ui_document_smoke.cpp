#include "runtime/function/ui/ui_document.h"
#include "runtime/function/ui/ui_manager.h"
#include <imgui.h>
#include <fstream>
#include <chrono>
#include <stdexcept>
#include <iostream>

using namespace Piccolo;
namespace fs = std::filesystem;

static void check(bool ok, const std::string& why)
{
    if (!ok) throw std::runtime_error(why);
}

int main()
{
    const auto dir = fs::temp_directory_path() / ("piccolo-ui-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(dir / "rows");
    struct Cleanup { fs::path dir; ~Cleanup() { fs::remove_all(dir); } } cleanup {dir};
    const auto file = dir / "panel.ui.json";
    const auto theme = dir / "theme.json";
    std::ofstream(theme) << R"({"row":{"height":24,"color":[125,221,201]}})";
    std::ofstream(dir/"rows/choice.json") << R"({"type":"Button","style":"row"})";
    std::ofstream(file) << R"({"type":"Panel","theme":"theme.json","layout":"vertical","width":"50%","anchor":"bottom-center",
        "padding":4,"children":[{"type":"Scroll","id":"view","height":48,"children":[
        {"type":"List","id":"options","template":"rows/choice.json","bind":"items","onSelect":"choose"}]},
        {"type":"Input","id":"name","bind":"name","height":24},
        {"type":"Panel","id":"grid","layout":"grid","columns":2,"spacing":4,"children":[
        {"type":"Progress","id":"hp","height":10,"bind":"percent"},{"type":"Custom","id":"map","height":10}]}],
        "animations":{"exit":[{"time":0,"opacity":1},{"time":0.05,"opacity":0}]}})";
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.DisplaySize = {800,600};
    io.IniFilename = nullptr;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures | ImGuiBackendFlags_HasGamepad;
    io.DeltaTime = .03f;
    UIDocument doc;
    check(doc.load(file),doc.error());
    doc.set("items",Json::array{"one",Json::object{{"text","two"},{"enabled",false}},"three","four"});
    doc.set("percent",.75);
    int choice = -1;
    UIRect custom;
    doc.custom("map",[&](GameCanvas&, UIRect rect){ custom = rect; });
    doc.on("choose",[&](int i){ choice = i; });
    auto frame = [&](float scale = 1.f){
        ImGui::NewFrame();
        doc.draw({40,30},{400,300},true,scale);
        ImGui::Render();
    };
    // A theme change without touching the screen must invalidate all template instances.
    auto stamp = fs::last_write_time(theme);
    std::ofstream(theme) << R"({"row":{"height":30,"color":[125,221,201]}})";
    fs::last_write_time(theme,stamp+std::chrono::seconds(2));
    frame();
    check(doc.rect("options.0").size.y == 30,"Stale theme");
    check(doc.rect("view").pos == Vector2(144,244) && custom.pos == Vector2(242,316) && custom.size.x == 94,"Anchored flow or grid geometry");
    check(doc.hit({150,305}) == "name","Clipped row blocked input");
    auto key = [&](ImGuiKey code){ io.AddKeyEvent(code,true); frame(); io.AddKeyEvent(code,false); frame(); };
    key(ImGuiKey_DownArrow);
    key(ImGuiKey_GamepadDpadDown);
    key(ImGuiKey_GamepadFaceDown);
    check(choice == 2 && doc.scroll("view") == 42,"Disabled row selected or focus not revealed");
    doc.reveal("options.3");
    frame();
    check(doc.scroll("view") == 72 && doc.hit({150,289}) == "options.3","Last row inaccessible");
    auto click = [&](float x,float y){
        io.AddMousePosEvent(x,y); io.AddMouseButtonEvent(0,true); frame();
        io.AddMouseButtonEvent(0,false); frame();
    };
    click(150,289);
    check(choice == 3,"Click lost original row index");
    click(150,300);
    io.AddInputCharactersUTF8("A中"); frame();
    key(ImGuiKey_Backspace);
    check(doc.get("name").string_value() == "A","Input split UTF-8 code point");
    io.AddInputCharactersUTF8("中B"); frame();
    key(ImGuiKey_LeftArrow); key(ImGuiKey_LeftArrow); key(ImGuiKey_Delete);
    io.AddInputCharactersUTF8("文"); frame();
    check(doc.get("name").string_value() == "A文B","Editing inside UTF-8 text corrupted a neighbour");
    doc.set("items", Json::array{"one"});
    frame();
    check(doc.scroll("view") == 0 && doc.rect("options.3").size.y == 0,"Stale list state after shrink");
    std::ofstream(dir/"cycle.json") << R"({"template":"cycle.json"})";
    check(!doc.build(Json::object{{"template","cycle.json"}},file) && !doc.error().empty(),"Recursive template accepted");
    frame(.5f);
    check(doc.rect("options.0").size.y == 15,"Broken replacement lost prior screen or scaled twice");
    doc.hide(); frame(); frame(); frame();
    check(!doc.visible() && doc.hit({150,300}).empty(),"Hidden screen intercepted input");
    doc.show(); frame();
    check(doc.hit({150,245}) == "options.0","Reopened screen not interactive");
    check(doc.build(Json::object{{"type","List"},{"id","items"},{"page",99},{"pageSize",2},
                                 {"items",Json::array{"first","second","$5"}},{"onSelect","choose"}},file),doc.error());
    frame();
    click(55,35);
    check(choice == 2 && doc.rect("items.0").size.x == 0,"Partial page lost its original index");
    Json::array layers {Json::object{{"type","Button"},{"onClick","choose"},{"height",40}},
                        Json::object{{"type","Popup"},{"id","modal"},{"y",50},{"height",80}}};
    check(doc.build(Json::object{{"type","Panel"},{"children",layers}},file),doc.error());
    click(55,35);
    check(choice == 2 && doc.hit({55,35}).empty(),"Click escaped popup");
    const unsigned char pixels[6*6*3] = {};
    std::ofstream(dir/"tile.ppm",std::ios::binary).write("P6\n6 6\n255\n",11).write(reinterpret_cast<const char*>(pixels),sizeof(pixels));
    check(doc.build(Json::object{{"type","Image"},{"image","tile.ppm"},{"slice",2},{"width",60},{"height",40}},file),doc.error());
    ImGui::NewFrame();
    doc.draw({40,30},{400,300},false);
    const auto& vertices = ImGui::GetForegroundDrawList()->VtxBuffer;
    bool corner = false, center = false;
    for (const auto& v : vertices)
    {
        corner |= v.pos.x == 42 && v.pos.y == 32 && v.uv.x > .32f && v.uv.x < .34f;
        center |= v.pos.x == 98 && v.pos.y == 68 && v.uv.y > .66f && v.uv.y < .67f;
    }
    check(corner && center,"Nine-slice image stretched the corners");
    ImGui::Render();
    ImGui::NewFrame();
    doc.draw({40,30},{400,300},false,.5f);
    bool scaled = false;
    for (const auto& v : ImGui::GetForegroundDrawList()->VtxBuffer)
        scaled |= v.pos.x == 41 && v.pos.y == 31 && v.uv.x > .32f && v.uv.x < .34f;
    check(scaled,"Preview scale changed source UVs");
    ImGui::Render();
    const auto fontFile = fs::path(__FILE__).parent_path().parent_path()/"editor/resource/PiccoloEditorFont.TTF";
    check(doc.build(Json::object{{"type","Text"},{"id","sample"},{"width","auto"},{"font",fontFile.string()},
                                {"text","WWWWiiii"},{"fontSize",24}},file),doc.error());
    ImGui::NewFrame();
    auto* original = ImGui::GetFont();
    doc.draw({40,30},{400,300},false);
    check(ImGui::GetFont() == original && io.Fonts->Fonts.back() != original,"Font scope leaked or ignored resource");
    const float expected = io.Fonts->Fonts.back()->CalcTextSizeA(24,FLT_MAX,0,"WWWWiiii").x;
    check(doc.rect("sample").size.x == expected,"Text layout used a different font than rendering");
    ImGui::Render();
    auto build = [&](const char* text) {
        std::string why;
        auto value = Json::parse(text,why);
        check(why.empty(),why);
        check(doc.build(value,file),doc.error());
        doc.play("enter");
        doc.focus("");
    };
    build(R"({"type":"Panel","height":200,"children":[
        {"type":"Text","visible":"$extra","text":"optional"},
        {"type":"Button","text":"persistent","width":80,"height":20,"background":"$ink","x":"$x"}]})");
    doc.set("extra",true); frame();
    const auto stable = doc.hit({60,36});
    doc.set("extra",false); frame();
    check(doc.hit({60,36}) == stable && doc.inspect(stable)["text"].string_value()=="persistent","Sibling visibility changed identity");
    frame();
    check(!doc.stats().bound && !doc.stats().placed && !doc.stats().measured,"Static frame rebuilt layout");
    doc.set("ink",Json::array{120,80,40}); frame();
    check(!doc.stats().measured && !doc.stats().textMeasures,"Color edit measured text");
    doc.set("x",35); frame();
    check(doc.rect(stable).pos.x==75 && !doc.stats().textMeasures,"Position edit changed text layout");
    UIDocument copy = doc;
    doc.set("x",70); frame();
    check(copy.rect(stable).pos.x==75 && doc.rect(stable).pos.x==110,"Copied index points at original tree");
    build(R"({"type":"Panel","height":200,"children":[{"type":"Panel","id":"tile","selected":true,
        "width":80,"height":40,"animations":{"selected":[{"time":0,"x":100,"scale":1.5}]},
        "children":[{"type":"Button","id":"inner","width":40,"height":30}]}]})");
    frame(); frame();
    check(doc.rect("inner").pos.x==120 && doc.rect("inner").size.x==60 && doc.hit({145,38})=="inner" &&
          doc.hit({55,38})!="inner","Selected subtree paint/hit transforms diverged or accumulated");
    build(R"({"type":"Button","id":"cue","height":20,"delay":0.25,"loop":true,"pingPong":true,
        "animations":{"slide":[{"time":0,"x":0},{"time":1,"x":100,"ease":"in"}]}})");
    doc.play("slide"); doc.seek(1.75f); frame(); frame();
    check(doc.rect("cue").pos.x==65,"Timeline seek ignored delay, easing, ping-pong or pause");
    build(R"({"type":"Panel","height":200,"children":[
        {"type":"Button","id":"source","height":40,"width":60,"index":7,"payload":{"item":"seed"}},
        {"type":"Button","id":"lower","height":40,"width":60,"y":60},
        {"type":"Button","id":"dest","height":40,"width":60,"x":100,"index":4,"onDrop":"move"},
        {"type":"Popup","id":"overlay","visible":"$open","height":80,"children":[{"type":"Button","id":"ok","height":20}]}]})");
    doc.set("open",false); doc.focus("source"); frame(); key(ImGuiKey_RightArrow);
    check(doc.focused()=="dest","Direction used source order instead of geometry");
    doc.set("open",true); frame(); key(ImGuiKey_Tab);
    check(doc.focused()=="ok","Modal did not trap focus");
    doc.set("open",false); frame();
    check(doc.focused()=="dest","Modal did not restore focus");
    UIDragEvent moved;
    doc.onDrop("move",[&](const UIDragEvent& event){ moved = event; });
    io.AddMousePosEvent(50,42); io.AddMouseButtonEvent(0,true); frame();
    io.AddMousePosEvent(155,44); frame(); io.AddMouseButtonEvent(0,false); frame();
    check(moved.source=="source" && moved.target=="dest" && moved.sourceIndex==7 && moved.targetIndex==4 &&
          moved.payload["item"].string_value()=="seed" && moved.mousePosition==Vector2(155,44),"Drag lost payload or endpoint");
    UIDocument modal;
    check(modal.build(Json::object{{"type","Button"},{"height",40},{"onClick","accept"}},file),modal.error());
    UIManager manager;
    int accepted = 0;
    modal.on("accept",[&](int){ ++accepted; });
    doc.focus("lower");
    for (bool down : {true,false})
    {
        io.AddMousePosEvent(50,42); io.AddMouseButtonEvent(0,down); ImGui::NewFrame();
        manager.submit(modal,UIManager::Layer::Modal,{40,30},{400,300});
        manager.submit(doc,UIManager::Layer::HUD,{40,30},{400,300});
        manager.draw();
        check(UIManager::capturesMouse() && UIManager::capturesKeyboard(),"Modal did not block game input");
        ImGui::Render();
    }
    check(accepted==1 && doc.focused()=="lower","Pointer leaked through upper layer");
    build(R"({"type":"Input","id":"amount","bind":"amount","numeric":true,"maxLength":3,"height":28})");
    doc.focus("amount"); frame();
    io.AddInputCharactersUTF8("8字9a12"); frame();
    check(doc.get("amount").string_value()=="891" && UIManager::capturesKeyboard(),"Numeric input or length limit ignored");
    auto shortcut = [&](ImGuiKey code) {
        const auto mod = io.ConfigMacOSXBehaviors ? ImGuiMod_Super : ImGuiMod_Ctrl;
        io.AddKeyEvent(mod,true); frame(); key(code); io.AddKeyEvent(mod,false); frame();
    };
    shortcut(ImGuiKey_A); io.AddInputCharactersUTF8("6"); frame();
    check(doc.get("amount").string_value()=="6","Select-all did not replace selection");
    shortcut(ImGuiKey_Z);
    check(doc.get("amount").string_value()=="891","Undo lost prior value");
    build(R"({"type":"Panel","height":30,"onAnimationEnd":"finished","children":[
        {"type":"Text","text":"fade","animations":{"exit":[{"time":0,"opacity":1},{"time":0.05,"opacity":0}]}}]})");
    int finished = 0;
    doc.on("finished",[&](int){ ++finished; });
    doc.hide(); frame(); doc.show(); frame();
    check(doc.visible() && !finished,"Interrupted child exit completed");
    doc.hide(); frame(); frame(); frame();
    check(!doc.visible() && finished==1,"Child exit did not complete exactly once");
    doc.show();
    const Json duplicate = Json::object{{"type","Button"},{"id","duplicate"}};
    check(!doc.build(Json::object{{"type","Panel"},{"children",Json::array{duplicate,duplicate}}},file),"Duplicate ID accepted");
    std::ofstream(dir/"badge.json") << R"({"type":"Panel","width":50,"height":20,"children":[{"type":"Text","id":"caption","text":"A","color":"@accent"}]})";
    std::ofstream(dir/"tokens.json") << R"({"variables":{"accent":[30,160,200]}})";
    build(R"({"type":"Panel","theme":"tokens.json","layout":"flex","width":300,"height":40,"children":[
        {"template":"badge.json","id":"one"},{"type":"Spacer"},{"template":"badge.json","id":"two"}]})");
    frame();
    check(doc.rect("one.caption").pos.x==40 && doc.rect("two.caption").pos.x==290 &&
          doc.inspect("two.caption")["props"]["color"][1].int_value()==160,"Scoped template, token or flex layout failed");
    build(R"({"type":"Panel","layout":"vertical","children":[
        {"type":"Checkbox","id":"check","bind":"enabledFlag","text":"OK"},
        {"type":"Tabs","id":"tabs","bind":"tabIndex","options":["one","two"]},
        {"type":"PageView","bind":"tabIndex","children":[{"type":"Text","id":"pageA","text":"first"},
        {"type":"RichText","id":"pageB","spans":["red",{"text":"green","color":[0,240,0]}]}]}]})");
    doc.focus("check"); frame(); key(ImGuiKey_Enter);
    check(doc.get("enabledFlag").bool_value() && doc.inspect("check")["text"].string_value()=="[x] OK","Checkbox did not reflect edit");
    doc.focus("tabs"); frame(); key(ImGuiKey_RightArrow);
    check(doc.get("tabIndex").int_value()==1 && !doc.rect("pageA").size.x && doc.rect("pageB.child1").pos.x>40 &&
          doc.inspect("pageB.child1")["text"].string_value()=="green","Tab selection did not render rich-text page");
    build(R"({"type":"List","id":"grid","key":"sku","layout":"grid","columns":2,"rowHeight":20,"height":20,"virtual":true,"bind":"skus"})");
    const Json apple = Json::object{{"sku","apple"},{"text","Apple"}}, pear = Json::object{{"sku","pear"},{"text","Pear"}};
    doc.set("skus",Json::array{apple,pear,"other","end"}); frame();
    check(doc.hit({250,35})=="grid.pear","Virtual grid column wrong");
    doc.set("skus",Json::array{pear,apple,"other","end"}); frame();
    check(doc.hit({250,35})=="grid.apple","Reordered grid lost business key");
    doc.reveal("grid.3"); frame();
    check(doc.hit({250,35})=="grid.3" && doc.scroll("grid")==20,"Virtual grid reveal missed last column");
    build(R"({"type":"Dropdown","id":"season","height":24,"options":["spring","summer"]})");
    doc.focus("season"); frame(); key(ImGuiKey_Enter); key(ImGuiKey_DownArrow); key(ImGuiKey_Enter);
    check(doc.get("season").int_value()==1,"Dropdown did not commit selected option");
    check(!doc.build(Json::object{{"type","Image"},{"image","missing.png"}},file),"Missing image accepted");
    build(R"({"type":"Panel","children":[{"type":"Text","visible":"$before","text":"A"},
        {"type":"Scroll","id":"persistentScroll","height":40,"children":[{"type":"Text","height":180,"text":"B"}]}]})");
    doc.set("before",true); frame(); doc.scrollTo("persistentScroll",58); frame();
    doc.set("before",false); frame();
    check(doc.scroll("persistentScroll")==58,"Hidden sibling reset scroll");
    doc.set("before",true); frame();
    check(doc.scroll("persistentScroll")==58,"Inserted sibling reset scroll");
    Json::array rows;
    for (int i=0;i<1000;++i) rows.emplace_back(std::to_string(i));
    doc.set("rows",std::move(rows));
    auto measureList = [&](bool windowed) {
        check(doc.build(Json::object{{"type","List"},{"id","long"},{"height",100},{"rowHeight",20},{"virtual",windowed},
            {"bind","rows"},{"row",Json::object{{"type","Button"},{"height",20}}}},file),doc.error());
        frame();
        const auto s = doc.stats();
        std::cout << (windowed ? "virtual" : "full") << ": nodes=" << s.nodes << " text=" << s.textMeasures << " CPU(ms)=" << s.cpuMs << '\n';
        return s;
    };
    const auto full = measureList(false), windowed = measureList(true);
    check(full.nodes==1001 && windowed.nodes<20 && windowed.textMeasures<20,"Virtual list materialized offscreen rows");
    doc.reveal("long.999"); frame();
    check(doc.hit({50,125})=="long.999" && doc.rect("long.0").size.y==0,"Virtual reveal retained stale window");
    doc.scrollTo("long",100); frame();
    check(doc.hit({50,31})=="long.5" && doc.scroll("long")==100,"Virtual scroll did not rebind window");
    doc.set("unrelated",1); frame();
    check(doc.scroll("long")==100 && !doc.stats().textMeasures,"Unrelated update lost scroll or measured rows");
    ImGui::DestroyContext();
    std::cout << "Checked retained layout, template reload, clipping, focus, input, scrolling and transitions\n";
}
