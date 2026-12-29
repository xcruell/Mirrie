#include "Styles/Effects.h"

#include <algorithm>

namespace mirrie
{

void Effects::ApplyTo(StageValues& values) const noexcept
{
    values.glow *= glow;
    values.rayLight *= rays;
    values.streakLight *= rays;
    values.particleShare = std::min(values.particleShare * particles, 1.0f);
}

} // namespace mirrie
