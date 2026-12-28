#pragma once

namespace sol { class state_view; }

namespace Piccolo
{
    void bindLuaGameState(sol::state_view lua);
}
