#include "building_editor.h"
#include "editor_job.h"
#include "runtime/function/framework/object/object.h"
#include "runtime/function/global/global_context.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include "room_construction.h"
#include <imgui_internal.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string_view>

namespace Narusaka
{
    namespace fs = std::filesystem;

    static std::string modelSource(const std::string& path, bool environment)
    {
        if (path.empty()) return {};
        const auto& assets = Piccolo::g_runtime_global_context.m_asset_manager;
        const auto* record = assets ? assets->registry().resolve(path) : nullptr;
        const fs::path file(record ? record->path : path);
        const auto model = file.stem().stem().string();
        if (file.parent_path().filename() != "narusaka" || file.parent_path().parent_path().filename() != "objects" ||
            file.filename() != model + ".object.json") return {};
        if (environment)
        {
            for (const auto* name : {"MarketBlossoms", "KitayamaCedar0", "KitayamaCedar1", "KitayamaCedar2",
                                     "KitayamaMeadows", "KitayamaPlotSod", "KitayamaPlotStone", "KitayamaPlotBranch",
                                     "KitayamaPlotStump", "KitayamaPlotSoil"})
                if (model == name) return model;
        }
        for (std::string_view prefix : {"NorthBlock", "SouthBlock"})
            if (model.size() == prefix.size()+1 && model.compare(0, prefix.size(), prefix) == 0 &&
                model.back() >= '0' && model.back() <= (prefix == "NorthBlock" ? '6' : '7'))
                return environment ? "StreetTree" : model;
        if (environment) return {};
        if (model == "KitayamaRuin" || model == "KitayamaHall") return model;
        if (model == "NorthShrine") return "shrine";
        if (model == "SouthMarket") return "Quay0";
        for (std::string_view prefix : {"MarketShop", "MarketStall"})
            if (model.size() == prefix.size()+1 && model.compare(0, prefix.size(), prefix) == 0 &&
                model.back() >= '0' && model.back() <= (prefix == "MarketStall" ? '5' : '7'))
                return model;
        return {};
    }

    bool BuildingEditor::supports(const Piccolo::GObject& object) const
    {
        return !modelSource(object.getDefinition(), environment).empty() || (!environment &&
            (object.getName()=="KitayamaHousePlot" || object.getName().find("Interior")!=std::string::npos));
    }

    void BuildingEditor::setSceneContext(const std::string& url, bool busy)
    {
        m_scene = fs::path(url).filename().string();
        m_busy = busy;
    }

    bool BuildingEditor::affectsScene() const
    {
        if (environment && m_source.find("Kitayama") == 0)
            return m_scene == "kitayama.level.json" ||
                   (m_source.find("KitayamaCedar") == 0 && m_scene == "kitayama_inner.level.json");
        if (m_group == "kitayama")
            return m_scene == (m_source == "KitayamaRuin" ? "kitayama.level.json" : "kitayama_inner.level.json");
        const std::string district = m_group == "shops" || m_group == "stalls" || m_source == "MarketBlossoms" ? "market" : "narusaka";
        return m_scene == district + ".level.json" || m_scene == district + "_night.level.json";
    }

    void BuildingEditor::openAsset(const std::string& path)
    {
        m_focus = m_visible = true;
        if (dirty())
        {
            m_status = "请先保存或重置草稿，再切换目标。";
            return;
        }
        const auto id=fs::path(path).stem().stem().string();
        if (!environment && (path=="rooms" || id=="KitayamaHousePlot" || id.find("Interior")!=std::string::npos))
            return editLayout(path=="rooms"?"":id);
        layoutMode=false;
        load(modelSource(path, environment));
    }

    void BuildingEditor::editLayout(const std::string& target)
    {
        rooms.open(target,m_scene);
        layoutMode=m_focus=m_visible=true;
    }

    void BuildingEditor::openInstance(const std::string& path,const std::string& name)
    {
        if (dirty()) { focusDraft(); return; }
        if (!environment && (path.empty() || name=="KitayamaHousePlot" || name.find("Interior")!=std::string::npos))
            return editLayout(name);
        openAsset(path);
        if (m_group=="shops") instance=name+"Interior";
    }

    void BuildingEditor::focusDraft()
    {
        m_focus = m_visible = true;
        if (layoutMode) return rooms.focusDraft();
        m_discard=true;
        m_status = environment ? "环境尚未保存。" : "建筑尚未保存。";
    }

    Json BuildingEditor::run(const char* action)
    {
        return runEditorJob(project / "tools/building_asset.py",
                            {{"action",action},{"source",m_source},{"version",m_version},{"environment",environment},
                             {"name",m_draft.name},{"spec",m_draft.spec}}, m_error);
    }

    void BuildingEditor::load(const std::string& source)
    {
        if (source!=m_source) instance.clear();
        m_source = source;
        m_history = {};
        m_pending = m_discard = false;
        m_status.clear();
        m_preview.clear();
        const auto result = run("open");
        m_draft = {result["spec"], {}};
        m_targets = result["targets"];
        m_presets = result["presets"];
        m_fields = result["fields"];
        m_gridPalette = result["gridPalette"];
        m_label = result["label"].string_value();
        m_scope = result["scope"].string_value();
        m_group = result["group"].string_value();
        if (!m_error.empty()) return;
        m_source = result["source"].string_value();
        m_version = result["version"].string_value();
        m_gridFloor = std::clamp(m_gridFloor,0,std::max(0,m_draft.spec["floors"].int_value()-1));
        parseBlocks();
        if (!m_preview.load(result)) m_error = "模型网格无效";
    }

    void BuildingEditor::apply(const Draft& draft)
    {
        m_pending |= draft.spec != m_draft.spec;
        m_draft = draft;
        m_status.clear();
        m_error.clear();
        if (gridSupported()) parseBlocks();
    }

    void BuildingEditor::change(const std::string& key, Json value, unsigned gesture)
    {
        Draft next = m_draft;
        if (key == "name") next.name = value.string_value();
        else if (key == "prefab")
        {
            auto spec = m_presets[value.string_value()].object_items();
            spec["sign"] = m_draft.spec["sign"];
            spec["prefab"] = value;
            next.spec = std::move(spec);
        }
        else
        {
            auto spec = m_draft.spec.object_items();
            spec[key] = std::move(value);
            next.spec = std::move(spec);
        }
        if (next.spec == m_draft.spec && next.name == m_draft.name) return;
        m_history.record({m_draft, next}, gesture);
        apply(next);
    }

    void BuildingEditor::header()
    {
        m_history.finishUnless(ImGui::GetActiveID());
        const bool wide = ImGui::GetContentRegionAvail().x > 480;
        ImGui::BeginDisabled(dirty());
        ImGui::SetNextItemWidth(wide ? -210.f : -1.f);
        std::string selected;
        if (ImGui::BeginCombo("##target",m_label.c_str(),ImGuiComboFlags_HeightLarge))
        {
            for (const auto& item : m_targets.array_items())
            {
                const bool current = item[0].string_value() == m_source;
                if (ImGui::Selectable(item[1].string_value().c_str(),current)) selected = item[0].string_value();
                if (current) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        ImGui::EndDisabled();
        if (!selected.empty()) load(selected);
        if (wide) ImGui::SameLine();
        if (ImGui::Button("重置")) load(m_source);
        const auto& io = ImGui::GetIO();
        const bool key = m_focused && !io.WantTextInput && !io.KeyAlt && (io.KeyCtrl || io.KeySuper) &&
                         ImGui::IsKeyPressed(ImGuiKey_Z, false);
        for (bool redo : {false,true})
        {
            ImGui::SameLine();
            ImGui::BeginDisabled(!m_history.next(redo));
            if (ImGui::Button(redo ? "重做" : "撤销") || (key && redo == io.KeyShift))
                m_history.step(redo, [&](const Edit& edit) { apply(redo ? edit.after : edit.before); return true; });
            ImGui::EndDisabled();
        }
    }

    void BuildingEditor::fields()
    {
        ImGui::TextWrapped("%s",m_scope.c_str());
        if (m_group == "lots")
        {
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("套用");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(-1);
            if (ImGui::BeginCombo("##preset",m_draft.spec["prefab"].string_value().c_str()))
            {
                for (const auto& [name,spec] : m_presets.object_items())
                    if (ImGui::Selectable(name.c_str(),m_draft.spec["prefab"] == name)) change("prefab",name);
                ImGui::EndCombo();
            }
        }
        ImGui::Separator();
        for (const auto& field : m_fields.array_items())
        {
            const auto& key = field["key"].string_value();
            const auto value = m_draft.spec[key];
            const auto* label = field["label"].string_value().c_str();
            if (value.is_bool())
            {
                bool checked = value.bool_value();
                if (ImGui::Checkbox(label,&checked)) change(key,checked);
                continue;
            }
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(label);
            ImGui::SameLine(2.8f * ImGui::GetFontSize());
            ImGui::PushID(key.c_str());
            ImGui::BeginDisabled(gridEnabled() && (key=="floors" || key=="width" || key=="depth"));
            if (field["integer"].bool_value())
            {
                const int step = key=="width" || key=="depth" ? 2 : 1;
                const int count = (field["hi"].int_value() - field["lo"].int_value())/step + 1;
                const float width = (ImGui::GetContentRegionAvail().x - (count-1)*ImGui::GetStyle().ItemSpacing.x)/count;
                for (int i=field["lo"].int_value(); i<=field["hi"].int_value(); i+=step)
                {
                    if (i!=field["lo"].int_value()) ImGui::SameLine();
                    if (i==value.int_value()) ImGui::PushStyleColor(ImGuiCol_Button,IM_COL32(39,122,119,255));
                    if (ImGui::Button(std::to_string(i).c_str(),{width,0})) change(key,i);
                    if (i==value.int_value()) ImGui::PopStyleColor();
                }
            }
            else if (value.is_number())
            {
                float n = float(value.number_value());
                ImGui::SetNextItemWidth(-1);
                if (ImGui::SliderFloat("##meters",&n,float(field["lo"].number_value()),float(field["hi"].number_value()),
                                       "%.2f m",ImGuiSliderFlags_AlwaysClamp))
                {
                    const float step=gridSupported() ? (key=="width" ? 2*cellSize : cellSize) : .01f;
                    change(key, std::round(n/step)*step, ImGui::GetItemID());
                }
            }
            else
            {
                const auto& options = field["options"].array_items();
                const auto current = std::find_if(options.begin(),options.end(),[&](const Json& o) { return o["value"]==value; });
                if (current!=options.end() && (*current)["color"].is_string())
                {
                    auto rgb = std::strtoul((*current)["color"].string_value().c_str(),nullptr,16);
                    ImGui::ColorButton("##color",{float(rgb>>16)/255,float((rgb>>8)&255)/255,float(rgb&255)/255,1},
                                       ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoDragDrop);
                    ImGui::SameLine();
                }
                ImGui::SetNextItemWidth(-1);
                if (ImGui::BeginCombo("##choice",current!=options.end() ? (*current)["label"].string_value().c_str() : ""))
                {
                    for (const auto& item : options)
                        if (ImGui::Selectable(item["label"].string_value().c_str(),item["value"]==value)) change(key,item["value"]);
                    ImGui::EndCombo();
                }
            }
            ImGui::EndDisabled();
            ImGui::PopID();
        }
        if (m_group=="buildings" || m_group=="lots")
        {
            ImGui::Separator();
            char name[49];
            std::snprintf(name,sizeof(name),"%s",m_draft.name.c_str());
            ImGui::SetNextItemWidth(-1);
            if (ImGui::InputTextWithHint("##name","另存为新预设（可选）",name,sizeof(name),ImGuiInputTextFlags_CharsNoBlank))
                change("name",name,ImGui::GetItemID());
        }
    }

    bool BuildingEditor::gridSupported() const
    {
        return !environment && (m_group=="lots" || m_group=="buildings" || m_group=="shops");
    }

    bool BuildingEditor::gridEnabled() const
    {
        return gridSupported() && m_draft.spec["blocks"].is_object();
    }

    Room BuildingEditor::gridRoom(int floor) const
    {
        Room r;
        const bool market=m_group=="shops";
        const int floors=m_draft.spec["floors"].int_value();
        r.w=market?6.f:float(m_draft.spec["width"].number_value());
        r.d=market?11.f:float(m_draft.spec["depth"].number_value());
        r.height=float(m_draft.spec["storey"].number_value());
        r.shell={.25f,.25f,2,1.25f,2.5f,2,7.75f,1.1f};
        r.door=market?1.25f:0.f;
        r.stairs=floors>1?(market?-1:1):0;
        r.floor=floor+1;
        r.top=r.floor==floors;
        return r;
    }

    void BuildingEditor::gridPaint(int floor, int layer, int x, int y, char material)
    {
        const auto room=gridRoom(floor);
        const RoomGrid grid(room);
        if (!grid.allowed(room,x,y,layer)) return;
        auto& rows = m_gridRows[{floor,layer}];
        if (rows.empty()) rows.assign(grid.ny,std::string(grid.nx,'.'));
        if (rows[y][x]==material) return;
        rows[y][x] = material;
        m_gridDirty = true;
    }

    void BuildingEditor::parseBlocks()
    {
        m_gridRows.clear();
        m_gridDirty = false;
        const auto& blocks = m_draft.spec["blocks"];
        if (!blocks.is_object()) return;
        const RoomGrid grid(gridRoom(0));
        const int nx=grid.nx,ny=grid.ny;
        for (const auto& entry : blocks.object_items())
        {
            int floor, layer;
            if (std::sscanf(entry.first.c_str(),"%d:%d",&floor,&layer)!=2) continue;
            std::vector<std::string> rows;
            for (const auto& row : entry.second.array_items())
            {
                std::string text = row.string_value();
                if (text.size()!=size_t(nx)) text.resize(nx,'.');
                rows.push_back(std::move(text));
            }
            rows.resize(ny,std::string(nx,'.'));
            m_gridRows[{floor,layer}] = std::move(rows);
        }
    }

    void BuildingEditor::commitBlocks(unsigned gesture)
    {
        if (!m_gridDirty) return;
        m_gridDirty = false;
        Json::object blocks;
        for (const auto& [coord,rows] : m_gridRows)
        {
            bool any = false;
            for (const auto& row : rows) if (row.find_first_not_of('.')!=std::string::npos) { any = true; break; }
            if (!any) continue;
            char key[8];
            std::snprintf(key,sizeof(key),"%d:%d",coord.first,coord.second);
            blocks[key] = Json(Json::array(rows.begin(),rows.end()));
        }
        change("blocks",std::move(blocks),gesture);
    }

    void BuildingEditor::starterBlocks()
    {
        m_gridRows.clear();
        for (int f=0;f<m_draft.spec["floors"].int_value();++f)
        {
            const auto room=gridRoom(f);
            const RoomGrid grid(room);
            const auto cells=grid.starter(room);
            for (int z=0;z<=grid.last;++z)
            {
                auto& rows=m_gridRows[{f,z}];
                for (int y=0;y<grid.ny;++y) rows.push_back(cells.substr(grid.index(0,y,z),grid.nx));
            }
        }
        m_gridDirty=true;
        commitBlocks(0);
    }

    void BuildingEditor::workbench()
    {
        if (ImGui::Button("空白拼装")) change("blocks",Json::object{});
        ImGui::SameLine();
        if (ImGui::Button("起始外壳")) starterBlocks();
        if (!gridEnabled()) return;
        ImGui::SameLine();
        if (ImGui::Button("参数化")) { change("blocks",nullptr); return; }
        ImGui::PushID("grid");
        const int floors=m_draft.spec["floors"].int_value();
        m_gridFloor=std::clamp(m_gridFloor,0,floors-1);
        const char* canvasId = "workbenchCanvas";
        // 顶部一行：楼层切换（每层一个按钮，当前层高亮）
        const char* floorNames[] = {"一层","二层","三层","四层","五层"};
        for (int f=0;f<floors;++f)
        {
            if (f) ImGui::SameLine();
            const bool selected=f==m_gridFloor;
            if (selected) ImGui::PushStyleColor(ImGuiCol_Button,IM_COL32(39,122,119,255));
            if (ImGui::Button(floorNames[f])) m_gridFloor=f;
            if (selected) ImGui::PopStyleColor();
        }
        const auto room=gridRoom(m_gridFloor);
        const RoomGrid grid(room);
        const int nx=grid.nx,ny=grid.ny;
        m_gridLayer=std::min(m_gridLayer,grid.last);
        ImGui::SameLine();
        ImGui::TextDisabled("%d × %d 格 · 0.25 m",nx,ny);
        // 高度层滑杆：-1 铺装 … 12 屋面（仅顶层）
        const int last = m_gridFloor==floors-1 ? 12 : 11;
        int layer = m_gridLayer;
        ImGui::SetNextItemWidth(-160);
        if (ImGui::SliderInt("##layer",&layer,-1,last,"高度 %d"))
            m_gridLayer = std::clamp(layer,-1,last);
        ImGui::SameLine();
        ImGui::TextDisabled("%s",m_gridLayer<0?"铺装层":m_gridLayer==12?"屋面层":"0.25 m × 高度层");
        // 工具与材质调色板
        const char* tools[] = {"绘制","擦除","矩形"};
        for (int t=0;t<3;++t)
        {
            if (t) ImGui::SameLine();
            const bool selected=t==int(m_gridTool);
            if (selected) ImGui::PushStyleColor(ImGuiCol_Button,IM_COL32(39,122,119,255));
            if (ImGui::Button(tools[t])) m_gridTool = GridTool(t);
            if (selected) ImGui::PopStyleColor();
        }
        int column=0;
        const int columns=std::max(1,int(ImGui::GetContentRegionAvail().x/(ImGui::GetFontSize()*4+12)));
        for (const auto& item : m_gridPalette.array_items())
        {
            if (column++%columns) ImGui::SameLine();
            const char code=item["value"].string_value()[0];
            const bool selected=code==m_gridMaterial;
            if (selected) ImGui::PushStyleColor(ImGuiCol_Button,IM_COL32(39,122,119,255));
            if (ImGui::Button(item["label"].string_value().c_str())) { m_gridMaterial=code; m_gridTool=m_gridTool==GridTool::Erase?GridTool::Paint:m_gridTool; }
            if (selected) ImGui::PopStyleColor();
        }
        const auto available=ImGui::GetContentRegionAvail();
        const float pitch=std::max(5.f,std::min(available.x/nx,available.y/ny));
        const float sizeX=pitch*nx,sizeY=pitch*ny;
        auto origin=ImGui::GetCursorScreenPos();
        origin.x+=std::max(0.f,(available.x-sizeX)/2);
        const auto draw = ImGui::GetWindowDrawList();
        const auto screen = [&](int x, int y) {
            return ImVec2(origin.x+x*pitch,origin.y+(ny-y)*pitch);
        };
        draw->PushClipRect(ImVec2(origin.x-4,origin.y-4),ImVec2(origin.x+sizeX+4,origin.y+sizeY+4),true);
        const auto rect = [&](int x0, int y0, int x1, int y1, ImU32 color) {
            const auto a = screen(std::min(x0,x1),std::max(y0,y1)+1);
            const auto b = screen(std::max(x0,x1)+1,std::min(y0,y1));
            draw->AddRectFilled(a,b,color);
        };
        // 底色 + 下一层虚影
        rect(0,0,nx-1,ny-1,IM_COL32(42,58,60,255));
        if (m_gridLayer>=0)
        {
            const auto below = m_gridRows.find({m_gridFloor,m_gridLayer-1});
            if (below!=m_gridRows.end())
                for (int y=0;y<ny;++y) for (int x=0;x<nx;++x)
                    if (below->second[y][x]!='.') rect(x,y,x,y,IM_COL32(88,106,104,170));
        }
        // 当前层
        const auto current = m_gridRows.find({m_gridFloor,m_gridLayer});
        const auto pigments = [&](const char* hex) {
            const unsigned rgb = std::strtoul(hex,nullptr,16);
            return IM_COL32((rgb>>16)&255,(rgb>>8)&255,rgb&255,235);
        };
        std::map<char,ImU32> tint;
        for (const auto& item : m_gridPalette.array_items())
            tint[char(item["value"].string_value()[0])] = pigments(item["color"].string_value().c_str());
        if (current!=m_gridRows.end())
            for (int y=0;y<ny;++y) for (int x=0;x<nx;++x)
            {
                const char code = current->second[y][x];
                if (code=='.') continue;
                const auto it = tint.find(code);
                rect(x,y,x,y,it==tint.end()?IM_COL32(150,150,150,235):it->second);
            }
        for (int y=0;y<ny;++y) for (int x=0;x<nx;++x)
            if (!grid.allowed(room,x,y,m_gridLayer)) rect(x,y,x,y,IM_COL32(0,0,0,100));
        // 矩形工具预览
        if (m_gridTool==GridTool::Rect && m_gridAnchorX>=0 && ImGui::IsMouseDown(ImGuiMouseButton_Left))
            rect(m_gridAnchorX,m_gridAnchorY,m_gridAnchorX2,m_gridAnchorY2,IM_COL32(255,214,120,110));
        // 网格线
        if (pitch>5.f)
        {
            const ImU32 line = IM_COL32(180,190,210,28);
            for (int x=0;x<=nx;++x) draw->AddLine(screen(x,0),screen(x,ny),line);
            for (int y=0;y<=ny;++y) draw->AddLine(screen(0,y),screen(nx,y),line);
        }
        draw->PopClipRect();
        // 指针交互：拖动插值用 gridLine（含两端），格坐标用 GridAxis::index
        ImGui::SetCursorScreenPos(origin);
        ImGui::InvisibleButton(canvasId,{sizeX,sizeY},ImGuiButtonFlags_MouseButtonLeft);
        const bool dragging = ImGui::IsItemActive();
        const Piccolo::GridAxis axis{pitch};
        const auto cellAt = [&](const ImVec2& p) -> std::pair<int,int> {
            if (!ImGui::IsItemHovered() && !dragging) return {-1,-1};
            if (p.x<origin.x || p.x>=origin.x+sizeX || p.y<origin.y || p.y>=origin.y+sizeY) return {-1,-1};
            return {axis.index(p.x-origin.x),ny-1-axis.index(p.y-origin.y)};
        };
        if (dragging)
        {
            const auto [cx,cy] = cellAt(ImGui::GetMousePos());
            if (cx>=0 && cy>=0)
            {
                if (m_gridAnchorX<0) { m_gridAnchorX=cx; m_gridAnchorY=cy; }
                if (m_gridTool==GridTool::Rect) { m_gridAnchorX2=cx; m_gridAnchorY2=cy; }
                else
                {
                    const char material = m_gridTool==GridTool::Erase ? '.' : m_gridMaterial;
                    Piccolo::gridLine(m_gridAnchorX,m_gridAnchorY,cx,cy,[&](int u,int v) {
                        gridPaint(m_gridFloor,m_gridLayer,u,v,material);
                    });
                    m_gridAnchorX=cx; m_gridAnchorY=cy;
                }
            }
        }
        else if (m_gridAnchorX>=0)
        {
            if (m_gridTool==GridTool::Rect)
            {
                const char material = m_gridTool==GridTool::Erase ? '.' : m_gridMaterial;
                for (int y=std::min(m_gridAnchorY,m_gridAnchorY2);y<=std::max(m_gridAnchorY,m_gridAnchorY2);++y)
                    for (int x=std::min(m_gridAnchorX,m_gridAnchorX2);x<=std::max(m_gridAnchorX,m_gridAnchorX2);++x)
                        gridPaint(m_gridFloor,m_gridLayer,x,y,material);
                m_gridDirty = true;
            }
            m_gridAnchorX = m_gridAnchorX2 = -1;
        }
        const unsigned canvas = ImGui::GetItemID();
        ImGui::PopID();
        if (m_gridDirty && !ImGui::IsAnyItemActive())
            commitBlocks(canvas);
    }

    bool BuildingEditor::footer()
    {
        const bool copy = !m_draft.name.empty();
        const bool blocked = !copy && m_busy && affectsScene();
        ImGui::PushTextWrapPos(0);
        if (!m_error.empty()) ImGui::TextColored({1,.57f,.41f,1},"%s",m_error.c_str());
        else if (blocked) ImGui::TextDisabled("请先保存当前关卡或完成场景切换。");
        else if (m_pending) ImGui::TextDisabled("松开后更新预览");
        else if (!m_status.empty()) ImGui::TextColored({.43f,.92f,.79f,1},"%s",m_status.c_str());
        else if (environment) ImGui::TextDisabled("发布会更新所有共用此造型的实例。");
        else ImGui::TextDisabled("%s",copy ? "仅创建预设，不替换场景。" : m_group=="kitayama" ? "仅更新当前神社" : "同步昼夜场景 · 家具由室内系统管理");
        ImGui::PopTextWrapPos();
        bool published = false;
        ImGui::BeginDisabled(!dirty() || blocked || !previewReady());
        if (ImGui::Button(copy ? "另存预设###publish" : "保存并发布###publish"))
        {
            const auto result = run("save");
            if (result["saved"].bool_value())
            {
                m_reload = result["reload"].bool_value() && affectsScene();
                if (copy) load(result["source"].string_value());
                else
                {
                    m_version = result["version"].string_value();
                    m_targets = result["targets"];
                    for (const auto& item : m_targets.array_items())
                        if (item[0].string_value() == m_source) m_label = item[1].string_value();
                    m_history.markSaved();
                }
                m_discard = false;
                m_status = environment ? "环境已保存。" : copy ? "已另存，可在街道地块中套用。" : "建筑已保存。";
                published = true;
            }
        }
        ImGui::EndDisabled();
        if (m_discard)
        {
            if (ImGui::GetContentRegionAvail().x>410) ImGui::SameLine();
            if (ImGui::Button("放弃更改并关闭"))
            {
                m_history = {};
                m_discard = m_visible = false;
            }
            ImGui::SameLine();
            if (ImGui::Button("继续编辑")) m_discard = false;
        }
        return published;
    }

    bool BuildingEditor::draw(unsigned dock)
    {
        if (!m_visible || !dock) return false;
        ImGui::SetNextWindowDockID(dock,ImGuiCond_FirstUseEver);
        if (m_focus) { ImGui::SetNextWindowFocus(); m_focus = false; }
        const bool shown = ImGui::Begin(title(),&m_visible,dirty() ? ImGuiWindowFlags_UnsavedDocument : 0);
        m_focused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
        m_visible = keepOpen(m_visible);
        if (!m_visible && dirty()) focusDraft();
        bool published = false;
        if (shown && !environment)
        {
            ImGui::BeginDisabled(dirty());
            if (layoutMode)
            {
                if (ImGui::Button("建筑外观"))
                {
                    const auto& room=rooms.room();
                    layoutMode=false;
                    load(room.plot?m_source:room.source);
                    if (m_group=="shops") instance=room.building;
                }
            }
            else if (ImGui::Button("建造与装修"))
                editLayout(m_group=="lots" || m_group=="shops" ? (instance.empty()?m_source:instance) : "");
            ImGui::SameLine();
            if (ImGui::Button("北山宅地")) editLayout("KitayamaHousePlot");
            ImGui::SameLine();
            if (ImGui::Button("南街宅地")) editLayout("SouthBlock3");
            ImGui::EndDisabled();
            ImGui::Separator();
        }
        if (shown && layoutMode) published=rooms.draw(m_visible);
        else if (shown)
        {
            header();
            ImGui::Separator();
            const auto area = ImGui::GetContentRegionAvail();
            const bool narrow = area.x < 540;
            const float height = std::max(250.f,area.y - 2*ImGui::GetFrameHeightWithSpacing() - 12);
            if (ImGui::BeginChild("##model",{narrow ? 0.f : area.x*.49f,narrow ? 300.f : height},0,ImGuiWindowFlags_NoScrollbar))
                m_preview.draw();
            ImGui::EndChild();
            if (!narrow) ImGui::SameLine();
            if (ImGui::BeginChild("##structure",{0,narrow ? 440.f : height}))
            {
                if (gridSupported())
                {
                    workbench();
                    ImGui::Separator();
                }
                fields();
            }
            ImGui::EndChild();
            if (m_pending && !ImGui::IsAnyItemActive())
            {
                m_pending = false;
                const auto result = run("preview");
                if (m_error.empty() && !m_preview.load(result)) m_error = "模型网格无效";
                if (!m_error.empty()) m_preview.clear();
            }
            ImGui::Separator();
            published = footer();
        }
        ImGui::End();
        return published;
    }
}
