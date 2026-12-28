#include "building_edit.h"

namespace Narusaka
{
    BuildingEdit::BuildingEdit(const RoomState& a,const RoomState& b):before(a),after(b)
    {
        if (a.room.courses!=b.room.courses || a.room.custom!=b.room.custom)
            shell.emplace(Shell{a.room.courses,a.room.blocks,a.room.custom},Shell{b.room.courses,b.room.blocks,b.room.custom});
        const auto& x=a.layout.pieces;
        const auto& y=b.layout.pieces;
        const size_t count=std::min(x.size(),y.size());
        while (first<count && samePiece(x[first],y[first])) ++first;
        size_t tail=0;
        while (tail<count-first && samePiece(x[x.size()-1-tail],y[y.size()-1-tail])) ++tail;
        before.pieces.assign(x.begin()+first,x.end()-tail);
        after.pieces.assign(y.begin()+first,y.end()-tail);
    }
    bool BuildingEdit::empty() const
    {
        return !shell && before.editable==after.editable && before.preset==after.preset && before.style==after.style &&
            before.stock==after.stock && std::equal(before.pieces.begin(),before.pieces.end(),after.pieces.begin(),after.pieces.end(),samePiece);
    }
    bool BuildingEdit::merge(const BuildingEdit& edit)
    {
        if (shell || edit.shell || first!=edit.first || after.pieces.size()!=edit.before.pieces.size()) return false;
        after=edit.after;
        return true;
    }
    void BuildingEdit::apply(RoomState& state,bool redo) const
    {
        const auto& from=redo?before:after;
        const auto& to=redo?after:before;
        auto& pieces=state.layout.pieces;
        const size_t n=from.pieces.size(),m=to.pieces.size();
        if (m>n) pieces.insert(pieces.begin()+first+n,to.pieces.begin()+n,to.pieces.end());
        if (m<n) pieces.erase(pieces.begin()+first+m,pieces.begin()+first+n);
        std::copy_n(to.pieces.begin(),std::min(n,m),pieces.begin()+first);
        if (shell)
        {
            const auto& side=redo?shell->second:shell->first;
            state.room.courses=side.courses;
            state.room.blocks=side.blocks;
            state.room.custom=side.custom;
        }
        state.layout.stock=to.stock;
        state.room.preset=to.preset;state.room.style=to.style;state.room.editable=to.editable;
    }
    std::string checkBuildingEdit(const RoomCatalog& c,const RoomState& state,const RoomState& next,const std::vector<RoomPose>& occupants)
    {
        auto problem=c.validate(next.room,next.layout,occupants);
        if (problem.empty() && state.room.editable && !mayEdit(state,next)) return "受保护的家具、柜内物品或仓库数量不允许此操作";
        return problem;
    }
}
