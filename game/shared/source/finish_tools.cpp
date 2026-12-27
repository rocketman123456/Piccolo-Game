#include "finish_tools.h"
#include "building_edit.h"
namespace Narusaka
{
    bool FinishTools::controls(const RoomCatalog& c,const RoomState&,RoomState&,int,const std::vector<RoomPose>&)
    {
        ImGui::Combo("操作",&mode,"连刷\0吸管\0整层材料替换\0擦除\0");
        ImGui::Combo("装修层",&layer,"墙面\0地板\0踢脚线\0墙顶线\0墙裙\0天花板\0铺贴方向\0门窗框\0");
        auto l=FinishLayer(layer);
        if(l==FinishLayer::Wall || (l>=FinishLayer::Skirt && l<=FinishLayer::Dado)) ImGui::Combo("墙侧",&face,"负侧 (-X/-Y)\0正侧 (+X/+Y)\0");
        auto select=[&](const char* label,char& value){auto it=c.materials.find(value);if(ImGui::BeginCombo(label,it==c.materials.end()?"选择材料":it->second.label.c_str())){for(const auto& [key,m]:c.materials)if(ImGui::Selectable(m.label.c_str(),value==key))value=key;ImGui::EndCombo();}};
        if(mode==2)select("替换来源",source);
        if(l==FinishLayer::Grain && mode!=2)ImGui::Combo("纹路",&direction,"东西向\0南北向\0");else select("装修材料",material);
        if(!feedback.empty())ImGui::TextWrapped("%s",feedback.c_str());return false;
    }
    bool FinishTools::canvas(const RoomCatalog& c,const RoomState& state,RoomState& result,int level,int x,int y,bool hovered,bool clicked,ImVec2 origin,float cell,const std::vector<RoomPose>& occupants)
    {
        const FinishLayer l=FinishLayer(layer);
        auto commit=[&](){bool ok=false;if(draft && changed){feedback=checkBuildingEdit(c,state,*draft,occupants);ok=feedback.empty();if(ok)result=std::move(*draft);}draft.reset();changed=false;return ok;};
        if(!hovered){if(draft)cancel();return false;}
        const auto target=finishHit(c,state,level,x,y,face,l);
        auto* draw=ImGui::GetWindowDrawList();const ImVec2 a{origin.x+x*cell,origin.y-(y+1)*cell},b{a.x+cell,a.y+cell};
        draw->AddRect(a,b,target.piece<0?IM_COL32(240,110,90,230):IM_COL32(92,230,165,255),0.f,2.f);
        if(clicked){cancel();if(mode==1){if(target.piece<0){feedback="此处没有所选装修层";return false;}char sampled=finishSample(state.layout.pieces[target.piece],target,l);
                if(sampled==' ')feedback="当前为建材原色";else if(l==FinishLayer::Grain)direction=sampled=='Y';else material=source=sampled;return false;}
            draft=state;lastX=x;lastY=y;if(mode==2){changed=replaceFinish(c,*draft,level,source,material)>0;if(!changed)feedback="本层没有可替换材料";return commit();}}
        if(!draft)return false;
        const int n=std::max(std::abs(x-lastX),std::abs(y-lastY));
        for(int i=n?1:0;i<=n;++i){int cx=n?lastX+std::lround(float((x-lastX)*i)/n):x,cy=n?lastY+std::lround(float((y-lastY)*i)/n):y;
            auto h=finishHit(c,*draft,level,cx,cy,face,l);if(h.piece<0)continue;
            changed|=finishPaint(c,draft->layout.pieces[h.piece],h,l,mode==3?' ':l==FinishLayer::Grain?(direction?'Y':'X'):material);
        }
        lastX=x;lastY=y;
        if(!ImGui::IsMouseDown(0))return commit();return false;
    }
}
