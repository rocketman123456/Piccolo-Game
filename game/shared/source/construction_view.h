#pragma once
#include "room.h"
#include <imgui.h>

namespace Narusaka
{
    // Room-local metres (+Z up). Perspective and orthographic views have the same
    // scale at the orbit target. No game world, renderer or ImGui context needed.
    struct ConstructionCamera
    {
        RoomPose target{};
        ImVec2 centre{};
        float yaw=32, pitch=54, scale=36, distance=24;
        bool perspective=false;
        struct Frame
        {
            RoomPose target, right, up, eyeAxis;
            ImVec2 centre;
            float scale,distance;
            bool perspective;
            struct Pixel { ImVec2 xy; float depth; };
            Pixel project(float x,float y,float z) const;
            bool plane(ImVec2 pixel,float z,ImVec2& point) const;
        };
        Frame frame() const;
    };

    class ConstructionView
    {
    public:
        bool draw(const RoomCatalog&,const RoomState&,RoomState&,int level,const std::vector<RoomPose>& occupants);
        void cancel();
    private:
        ConstructionCamera camera;
        std::string selected,feedback,room;
        int floor=-1;
        enum Drag { None, XY, X, Y, Turn, Height } drag=None;
        float height=0,anchorPitch=0;
        ImVec2 grab{};
        float grabHeight=0, zoom=1;
        bool roofs=false;
    };
}
