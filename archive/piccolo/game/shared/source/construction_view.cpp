#include "construction_view.h"
#include "building_edit.h"
#include "building_finish.h"
#include <limits>

namespace Narusaka
{
    namespace
    {
        constexpr float rad=.01745329252f;
        float dot(RoomPose a,RoomPose b){return a.x*b.x+a.y*b.y+a.z*b.z;}
        float cross(ImVec2 a,ImVec2 b,ImVec2 c){return (b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);}
        using Pixel=ConstructionCamera::Frame::Pixel;
        struct Face { Pixel p[4]; float depth; ImU32 color; int piece; };
        // Interpolate reciprocal camera depth in perspective, not the depth of the face centre.
        float hit(const Face& f,ImVec2 m,bool perspective)
        {
            for(int i=1;i<=2;++i){const auto &a=f.p[0],&b=f.p[i],&c=f.p[i+1];
                const float area=cross(a.xy,b.xy,c.xy);if(std::abs(area)<.001f)continue;
                const float u=cross(b.xy,c.xy,m)/area,v=cross(c.xy,a.xy,m)/area,w=1-u-v;
                if(std::min({u,v,w})>=0)return perspective?1/(u/a.depth+v/b.depth+w/c.depth):u*a.depth+v*b.depth+w*c.depth;
            }
            return std::numeric_limits<float>::infinity();
        }
        float separation(ImVec2 a,ImVec2 b){return std::hypot(a.x-b.x,a.y-b.y);}
    }
    ConstructionCamera::Frame ConstructionCamera::frame() const
    {
        const float c=std::cos(yaw*rad),s=std::sin(yaw*rad),v=std::cos(pitch*rad),u=std::sin(pitch*rad);
        return {target,{c,s,0,0},{-u*s,u*c,v,0},{v*s,-v*c,u,0},centre,scale,distance,perspective};
    }
    Pixel ConstructionCamera::Frame::project(float x,float y,float z) const
    {
        const RoomPose delta{x-target.x,y-target.y,z-target.z,0};const float depth=distance-dot(delta,eyeAxis);
        const float units=perspective?scale*distance/std::max(.01f,depth):scale;
        return {{centre.x+dot(delta,right)*units,centre.y-dot(delta,up)*units},depth};
    }
    bool ConstructionCamera::Frame::plane(ImVec2 pixel,float z,ImVec2& p) const
    {
        const float x=(pixel.x-centre.x)/scale,y=(centre.y-pixel.y)/scale;
        const RoomPose offset{x*right.x+y*up.x,x*right.y+y*up.y,y*up.z,0};
        const float k=perspective?1/distance:0, dz=offset.z*k-eyeAxis.z;
        if(std::abs(dz)<.00001f)return false;
        const float t=(z-target.z-offset.z)/dz;
        if(perspective && t<=-distance+.01f)return false;
        p={target.x+offset.x+t*(offset.x*k-eyeAxis.x),target.y+offset.y+t*(offset.y*k-eyeAxis.y)};return true;
    }
    void ConstructionView::cancel(){drag=None;selected.clear();feedback.clear();}

    bool ConstructionView::draw(const RoomCatalog& c,const RoomState& state,RoomState& result,int level,const std::vector<RoomPose>& occupants)
    {
        const Room& r=state.room;const float base=level*r.height;
        if(room!=r.id || floor!=level){cancel();if(room!=r.id){zoom=1;camera.target={0,r.d/2,0,0};}room=r.id;floor=level;camera.target.z=base+r.height*.35f;}
        ImGui::PushID(this);
        if(ImGui::Button(camera.perspective?"透视":"正交")){camera.perspective=!camera.perspective;drag=None;}
        ImGui::SameLine();if(ImGui::Button("俯视")){camera.yaw=0;camera.pitch=90;drag=None;}
        ImGui::SameLine();if(ImGui::Button("复位")){camera.yaw=32;camera.pitch=54;camera.target={0,r.d/2,base+r.height*.35f,0};zoom=1;drag=None;}
        ImGui::SameLine();ImGui::Checkbox("屋顶",&roofs);
        ImGui::TextWrapped("右拖环绕，选中窗户或挂件后上下右拖调高 · 中拖平移 · 滚轮缩放 · 拖动 X / Y / R · Esc 取消");
        const auto at=ImGui::GetCursorScreenPos(),avail=ImGui::GetContentRegionAvail();
        const ImVec2 size{std::max(1.f,avail.x),std::clamp(avail.y-60,200.f,440.f)},end{at.x+size.x,at.y+size.y};
        ImGui::InvisibleButton("##construction",size,ImGuiButtonFlags_MouseButtonLeft|ImGuiButtonFlags_MouseButtonRight|ImGuiButtonFlags_MouseButtonMiddle);
        const bool over=ImGui::IsItemHovered(),active=ImGui::IsItemActive();const auto& io=ImGui::GetIO();const auto m=io.MousePos;
        if((over||active) && (drag==None || drag==Height)){
            if(over)zoom=std::clamp(zoom*std::pow(1.15f,io.MouseWheel),.3f,6.f);
            if(active && ImGui::IsMouseDragging(1)){camera.yaw=std::remainder(camera.yaw-io.MouseDelta.x*.55f,360.f);camera.pitch=std::clamp(camera.pitch+io.MouseDelta.y*.45f,12.f,90.f);}
        }
        camera.centre={at.x+size.x/2,at.y+size.y/2};camera.scale=zoom*std::min(size.x,size.y)/(1+std::hypot(r.w,r.d));camera.distance=2*std::hypot(r.w,r.d)+r.height;
        auto cam=camera.frame();
        if(active && ImGui::IsMouseDragging(2)){ImVec2 a,b;if(cam.plane({m.x-io.MouseDelta.x,m.y-io.MouseDelta.y},base,a)&&cam.plane(m,base,b)){
            camera.target.x=std::clamp(camera.target.x+a.x-b.x,-r.w,r.w);camera.target.y=std::clamp(camera.target.y+a.y-b.y,-r.d/2,1.5f*r.d);cam=camera.frame();}}
        const bool click=over && ImGui::IsMouseClicked(0);
        if(ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Escape))cancel();
        auto* dl=ImGui::GetWindowDrawList();dl->PushClipRect(at,end,true);dl->AddRectFilled(at,end,IM_COL32(31,36,42,255));
        auto line=[&](float x,float y,float u,float v){dl->AddLine(cam.project(x,y,base).xy,cam.project(u,v,base).xy,IM_COL32(115,128,138,130));};
        for(float x=-r.w/2;x<=r.w/2;x+=Room::cell)line(x,0,x,r.d);
        for(float y=0;y<=r.d;y+=Room::cell)line(-r.w/2,y,r.w/2,y);
        std::vector<Face> faces;
        auto box=[&](RoomPose p,float w,float d,float h,int idx,unsigned rgb,bool ramp=false){
            const float cs=std::cos(p.angle*rad),sn=std::sin(p.angle*rad);Pixel corners[8];
            for(int k=0;k<8;++k){float x=(k&1?.5f:-.5f)*w,y=(k&2?.5f:-.5f)*d;
                corners[k]=cam.project(p.x+x*cs-y*sn,p.y+x*sn+y*cs,p.z+(k&4?(!ramp||(k&2)?h:.03f):0));}
            // Screen Y points down; reverse outward faces to get DrawList's clockwise winding.
            constexpr int sides[][4]={{4,5,7,6},{0,1,5,4},{1,3,7,5},{3,2,6,7},{2,0,4,6},{0,2,3,1}};
            for(int j=0;j<6;++j){Face f{};f.piece=idx;float shade=j==0?1.f:j%2?.78f:.64f;
                f.color=IM_COL32(int((rgb>>16)*shade),int(((rgb>>8)&255)*shade),int((rgb&255)*shade),255);
                for(int k=0;k<4;++k){f.p[k]=corners[sides[j][3-k]];f.depth+=f.p[k].depth*.25f;}
                if(std::all_of(f.p,f.p+4,[](Pixel v){return v.depth>.01f;}) && cross(f.p[0].xy,f.p[1].xy,f.p[2].xy)>.001f)faces.push_back(f);
            }
        };
        for(const auto& mod:r.modules)if(mod.kind!="roof" || roofs){const bool slab=mod.kind=="slab",roof=mod.kind=="roof";
            box({mod.x,mod.y,slab?-.05f:roof?r.ceilingZ():0,0},mod.w,mod.d,slab?.05f:roof?r.shell.ceiling:r.ceilingZ(),-1,slab?0x5b6667:mod.kind=="window"?0x75aabe:0xb5a183,mod.kind=="stairs");}
        for(const auto& b:r.blocks)if(roofs || b.z-b.h/2<r.ceilingZ()-.001f)box({b.x,b.y,b.z-b.h/2,0},b.w,b.d,b.h,-1,b.color&0xffffff);
        const auto& pieces=state.layout.pieces;int chosen=-1;
        for(int i=0;i<int(pieces.size());++i){const auto& p=pieces[i];if(p.storey!=level)continue;
            const auto& f=c.furniture.at(p.type);if(!roofs && f.mount=="roof")continue;
            auto pos=localPose(c,r,state.layout,p);if(f.mount=="slab" || f.mount=="roof")pos.z-=f.h;
            if(f.windowHeight){pos.z+=p.sill*Room::cell;}
            const float extent=f.windowHeight?f.windowHeight*Room::cell:f.h;
            unsigned color=f.windowHeight?0x77d4e8:f.mount=="edge"?0xd6ba96:f.mount=="slab"?0x8e8470:f.mount=="roof"?0x986958:0x75a1b4;
            if(p.id==selected){
                chosen=i;
                if(over && ImGui::IsMouseClicked(1) && (f.windowHeight || f.mount=="wall")){
                    drag=Height;anchorPitch=-camera.pitch;height=f.windowHeight?p.sill*Room::cell:p.wallHeight;feedback.clear();
                }
            }
            box(pos,f.w,f.d,extent,i,color,f.mount=="stairs");}
        std::stable_sort(faces.begin(),faces.end(),[](const Face& a,const Face& b){return a.depth>b.depth;});
        int picked=-1;float nearest=std::numeric_limits<float>::infinity();
        auto paint=[&](const Face& face,ImU32 tint){const auto* p=face.p;
            dl->AddQuadFilled(p[0].xy,p[1].xy,p[2].xy,p[3].xy,tint?tint:face.color);
            dl->AddQuad(p[0].xy,p[1].xy,p[2].xy,p[3].xy,face.piece>=0 && face.piece==chosen?IM_COL32_WHITE:IM_COL32(50,55,60,140));};
        for(const auto& face:faces){paint(face,0);if(click){
            const float depth=hit(face,m,cam.perspective);
            // A window shares its front plane with the supporting wall.
            const bool window=face.piece>=0 && isWindow(pieces[face.piece].type);
            if(std::isfinite(depth) && (depth<nearest-.001f || (window && depth<=nearest+.001f))){nearest=depth;picked=face.piece;}
        }}
        for(const auto& p:occupants)if(p.z>=base-.01f && p.z<base+r.height){const auto head=cam.project(p.x,p.y,p.z+1.65f).xy;
            dl->AddLine(cam.project(p.x,p.y,p.z).xy,head,IM_COL32(245,150,95,255),4);dl->AddCircleFilled(head,4,IM_COL32(245,150,95,255));}
        Drag handle=None;
        if(chosen>=0){const auto& p=pieces[chosen];const auto& f=c.furniture.at(p.type);const auto pos=localPose(c,r,state.layout,p);
            const float z=pos.z+(f.mount=="slab"||f.mount=="roof"?0:f.windowHeight?(p.sill+f.windowHeight)*Room::cell:f.h);
            const auto origin=cam.project(pos.x,pos.y,z).xy;
            auto axis=[&](float dx,float dy,Drag kind,const char* label,ImU32 color){auto tip=cam.project(pos.x+dx,pos.y+dy,z).xy;
                float len=std::max(.001f,separation(tip,origin));tip={origin.x+34*(tip.x-origin.x)/len,origin.y+34*(tip.y-origin.y)/len};
                dl->AddLine(origin,tip,color,2);dl->AddCircleFilled(tip,6,color);dl->AddText({tip.x+6,tip.y-8},color,label);
                if(separation(m,tip)<=9)handle=kind;};
            axis(1,0,X,"X",IM_COL32(248,105,96,255));axis(0,1,Y,"Y",IM_COL32(93,223,148,255));axis(-1,-1,Turn,"R",IM_COL32(248,198,85,255));
            if(click && handle!=None && cam.plane(m,z,grab)){drag=handle;grabHeight=z;feedback.clear();}
        }
        if(click && handle==None){chosen=picked;feedback.clear();selected=chosen<0?"":pieces[chosen].id;drag=None;
            if(chosen>=0){const auto pos=localPose(c,r,state.layout,pieces[chosen]);grabHeight=pos.z;if(cam.plane(m,grabHeight,grab))drag=XY;}}
        bool committed=false;
        if(chosen<0)drag=None;
        const int button=drag==Height?1:0;
        if(chosen>=0 && drag!=None && (ImGui::IsMouseDown(button)||ImGui::IsMouseReleased(button))){
            ImVec2 now;const bool release=ImGui::IsMouseReleased(button);
            if(over && (drag==Height || (cam.plane(m,grabHeight,now) && separation(now,grab)>.001f))){
                const auto& old=pieces[chosen];const auto& f=c.furniture.at(old.type);Piece candidate=old;
                if(drag==Height){
                    height=pitchedHeight(r,f,height,-camera.pitch,anchorPitch);
                    if(f.windowHeight)candidate.sill=std::lround(height/Room::cell);
                    else candidate.wallHeight=height;
                }else{
                    auto target=localPose(c,r,state.layout,old);target.z=old.wallHeight;
                    if(drag==Turn){float turn=std::remainder((std::atan2(now.y-target.y,now.x-target.x)-std::atan2(grab.y-target.y,grab.x-target.x))/rad,360.f);
                        const float step=buildingPart(f)?90.f:15.f;target.angle+=step*std::round(turn/step);}
                    else{if(drag!=Y)target.x+=now.x-grab.x;if(drag!=X)target.y+=now.y-grab.y;}
                    c.attach(state,candidate,target);
                    if(buildingPart(f))rotateFinish(candidate,int(std::lround((candidate.angle-old.angle)/90)));
                }
                if(!samePiece(old,candidate)){RoomState next=state;next.layout.pieces[chosen]=std::move(candidate);
                    feedback=old.locked?"物件已锁定":checkBuildingEdit(c,state,next,occupants);
                    const auto pos=localPose(c,r,next.layout,next.layout.pieces[chosen]);const auto start=faces.size();
                    auto ghost=pos;if(f.mount=="slab"||f.mount=="roof")ghost.z-=f.h;if(f.windowHeight)ghost.z+=next.layout.pieces[chosen].sill*Room::cell;
                    box(ghost,f.w,f.d,f.windowHeight?f.windowHeight*Room::cell:f.h,chosen,0,f.mount=="stairs");
                    for(size_t i=start;i<faces.size();++i)paint(faces[i],feedback.empty()?IM_COL32(70,220,135,180):IM_COL32(244,86,82,195));
                    if(release && feedback.empty()){result=std::move(next);committed=true;feedback="已应用";}
                }else feedback.clear();
            }else if(release && !over)feedback="已取消放置";
            if(release)drag=None;
        }else if(!ImGui::IsMouseDown(button))drag=None;
        dl->PopClipRect();
        if(chosen>=0){const auto& f=c.furniture.at(pieces[chosen].type);const auto pos=localPose(c,r,state.layout,pieces[chosen]);
            if(f.windowHeight || f.mount=="wall"){
                const auto& item=committed?result.layout.pieces[chosen]:pieces[chosen];
                const float z=drag==Height?height:f.windowHeight?item.sill*Room::cell:item.wallHeight;
                ImGui::TextWrapped("%s · 距本层地面 %.0f 厘米",f.name.c_str(),100*z);
            }else ImGui::TextWrapped("%s · %.2f × %.2f × %.2f m · (%.2f, %.2f, %.2f) · %.0f°",f.name.c_str(),f.w,f.d,f.h,pos.x,pos.y,pos.z,pos.angle);}
        if(!feedback.empty())ImGui::TextWrapped("%s",feedback.c_str());
        ImGui::PopID();return committed;
    }
}
