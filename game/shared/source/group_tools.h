#pragma once
#include "building_blueprint.h"
#include "imgui.h"
#include <filesystem>
#include <set>
#include <string>
#include <vector>

namespace Narusaka
{
    // 家具多选、永久组合（成组/解组/整体移动旋转）、阵列、镜像，以及带名称/分类/搜索/缩略图/材料统计的可视化蓝图库。
    class GroupTools
    {
    public:
        // ImGui 选项区。返回 true 时 result 已写入，主进程直接提交。
        bool controls(const RoomCatalog&,const RoomState&,RoomState&,int level,const std::filesystem::path& directory,
                      const std::vector<RoomPose>& occupants);
        // 平面画布：绘制选中与预览并响应点击（origin 为左下角像素，y 向上；x,y 为格坐标）。
        bool canvas(const RoomCatalog&,const RoomState&,RoomState&,int level,int x,int y,bool hovered,bool clicked,
                    ImVec2 origin,float cell,const std::vector<RoomPose>& occupants);
        void cancel() {drag=false;selected.clear();feedback.clear();}
        static std::string regroup(const RoomCatalog&,const RoomState&,RoomState&,const std::set<std::string>& roots,const std::string& group,const std::vector<RoomPose>& occupants={});
        static std::string transform(const RoomCatalog&,const RoomState&,RoomState&,const std::set<std::string>& roots,int dx,int dy,int quarterTurns,const std::vector<RoomPose>& occupants={});
        static std::string placeCopies(const RoomCatalog&,const RoomState&,RoomState&,const BuildingBlueprint&,int level,int x,int y,int cols,int rows,int gapX,int gapY,const std::vector<RoomPose>& occupants={});
        const std::vector<std::string>& selection() const {return selected;}
    private:
        enum Op { Select=0, Group=1, Ungroup=2, Move=3, Array=4, Mirror=5, Library=6 };
        int op=Select;
        bool drag=false;
        int start[2]={0,0};                  // 拖动起点（格）
        char name[64]="",search[64]="",category[32]="客厅";
        std::string feedback,filter;         // filter: 库分类筛选
        int count[2]={2,2},gap[2]={2,2};     // 阵列列/行数与间距（格）
        int turn=0;                          // 库粘贴旋转（90° 步）
        std::vector<std::string> selected;
        std::filesystem::path libraryDir;
        std::vector<BlueprintCard> library;
        std::string picked;                  // 库中选中的蓝图文件
        BuildingBlueprint pasteParts;        // 已读取的库蓝图
        std::string pasteFile;
        void drawCard(const BlueprintCard&,ImVec2 at) const;
        std::vector<std::string> hitRoots(const RoomCatalog&,const RoomState&,int level,float px,float py) const;
        std::vector<std::string> boxRoots(const RoomCatalog&,const RoomState&,int level,int x0,int y0,int x1,int y1) const;
    };
}
