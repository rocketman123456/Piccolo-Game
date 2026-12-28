#include "story_editor_studio.h"
#include "story_editor_widgets.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/physics/physics_scene.h"
#include "runtime/function/render/render_camera.h"
#include "runtime/function/story/story_asset.h"

namespace Piccolo
{
    using namespace ImGui;
    using namespace StoryWidgets;

    void StoryEditor::Studio::dependencies()
    {
        TextWrapped("输入分类或 ID 检查引用。左侧是使用位置，右侧是所需资源。点击右侧可追踪下一级。 ");
        input("筛选资源",referenceFilter);
        SameLine();
        if (SmallButton("清除筛选")) referenceFilter.clear();
        if (!BeginTable("references", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollY)) return;
        TableSetupColumn("使用位置");
        TableSetupColumn("依赖资源");
        TableSetupScrollFreeze(0,1);
        TableHeadersRow();
        Json full = root;
        put(full,"states",states);
        int i=0;
        for (const auto& ref : storyReferences(full))
        {
            if (ref.source.find(referenceFilter)==String::npos && ref.target.find(referenceFilter)==String::npos) continue;
            Scope row(i++);
            TableNextColumn();
            TextWrapped("%s",ref.source.c_str());
            TableNextColumn();
            if (Selectable(ref.target.c_str())) referenceFilter = ref.target;
        }
        EndTable();
    }

    bool StoryEditor::pickingAnchor(const std::string& url) const
    {
        const auto& doc = *m_studio;
        return doc.assets.visible && doc.url==url && doc.assets.page==Studio::Page::Life && !doc.anchorPick.empty() &&
               doc.root["locations"][doc.anchorPick].is_object();
    }

    void StoryEditor::drawAnchors(const Level& level,const RenderCamera& camera,float x,float y,float w,float h,bool hovered)
    {
        auto& doc = *m_studio;
        if (doc.url!=level.getStoryUrl() || !doc.loaded) return;
        const auto vp = camera.getPersProjMatrix()*camera.getLookAtMatrix();
        auto* draw = GetWindowDrawList();
        const auto& locations = doc.root["locations"];
        const auto screen = [&](const Json& point,ImVec2& at) {
            if (point.array_items().size()!=3) return false;
            const auto clip = vp*Vector4(float(point[0].number_value()),float(point[1].number_value()),
                                         float(point[2].number_value())+.06f,1);
            if (clip.w<=.05f) return false;
            at = {x+(1+clip.x/clip.w)*w*.5f,y+(1+clip.y/clip.w)*h*.5f};
            return true;
        };
        constexpr unsigned marker = IM_COL32(126,239,212,255);
        for (const auto& [id, loc] : locations.object_items())
        {
            ImVec2 p,q;
            if (!screen(loc["position"],p)) continue;
            for (const auto& other : loc["links"].array_items())
                if (screen(locations[other.string_value()]["position"],q)) draw->AddLine(p,q,IM_COL32(108,213,244,150),2);
            draw->AddCircleFilled(p,5,id==doc.anchorPick ? IM_COL32(255,198,85,255) : marker);
            draw->AddText({p.x+7,p.y-8},marker,loc["label"].string_value().c_str());
        }
        if (!pickingAnchor(level.getStoryUrl())) return;
        if (IsKeyPressed(ImGuiKey_Escape)) {doc.anchorPick.clear(); return;}
        if (!hovered) return;
        const auto mouse=GetMousePos();
        const auto at=vp.inverse()*Vector3((mouse.x-x)*2/w-1,(mouse.y-y)*2/h-1,.5f);
        const auto scene=level.getPhysicsScene().lock();
        std::vector<PhysicsHitInfo> hits;
        if (!scene || !scene->raycast(camera.position(),(at-camera.position()).normalisedCopy(),1000.f,hits) ||
            hits.front().hit_normal.z<.65f)
        {
            SetTooltip("请选择地面或缓坡，Esc 取消");
            return;
        }
        const auto p=hits.front().hit_position+Vector3(0,0,.03f);
        SetTooltip("%s · %.2f, %.2f, %.2f\n单击放置，Esc 取消",doc.anchorPick.c_str(),p.x,p.y,p.z);
        if (!IsMouseClicked(ImGuiMouseButton_Left)) return;
        Json entry=locations[doc.anchorPick], table=locations, updated=doc.root;
        put(entry,"position",Array {p.x,p.y,p.z});
        put(table,doc.anchorPick,entry);
        put(updated,"locations",table);
        doc.change({},updated);
        doc.anchorPick.clear();
    }
}
