#pragma once

#include "editor/include/animation_edit.h"
#include <optional>

namespace Piccolo
{
    std::optional<AnimationEdit::Machine> drawAnimationMachine(AnimationComponent& animation);
}
