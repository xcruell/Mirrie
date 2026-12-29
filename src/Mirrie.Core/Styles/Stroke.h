#pragma once

namespace mirrie
{

// Notices when one of the onsets of MusicFeatures jumps up.
class Stroke
{
public:
    // Once for each step. How strong the stroke is that begins right now, or 0.
    float Follow(float onset) noexcept
    {
        constexpr float LeastJump = 0.15f;
        const bool isStriking = onset > m_last + LeastJump;
        m_last = onset;
        return isStriking ? onset : 0;
    }

private:
    float m_last{};
};

} // namespace mirrie
