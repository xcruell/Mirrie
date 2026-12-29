#pragma once

#include "Styles/Palette.h"
#include "Styles/SeededRandom.h"
#include "Styles/StyleCatalog.h"

namespace mirrie
{

// An endless flight through a tunnel. It consists of sections with walls of their own. The next one begins
// exactly where the drop is, if that is known.
class WormholeRules : public StyleRules
{
public:
    explicit WormholeRules(uint64_t seed);

    [[nodiscard]] StageValues Step(const MusicFeatures& music, float trip) override;
    [[nodiscard]] StageValues Between(const StageValues& values, float share) const override;
    void AddTo(StageValues& picture, const StageValues& own) const override;

private:
    // How the walls look.
    struct Section
    {
        // Folds around the tunnel, how deep they are, and how far they turn along it.
        float folds{};
        float foldDepth{};
        float twist{};
        // Rings across the tunnel.
        float ribs{};
        // How fine the pattern is and how far it is distorted.
        float patternScale{};
        float patternWarp{};
        // Where in the colors it starts.
        float color{};
        // How much of the wall shines.
        float veins{};
        // What it is made of, as in WormholeSource.hlsl, and how angular the tunnel is.
        float material{};
        float corners{};
    };

    // A stroke that runs through the tunnel.
    struct Shock
    {
        float distance{1000};
        float strength{};
    };

    [[nodiscard]] Section ChooseSection();
    void MoveBorder(const MusicFeatures& music, float speed);
    void SendShocks(const MusicFeatures& music);

    SeededRandom m_random;
    Palette m_palette;
    // Of the last section that was chosen. Before the sections, because choosing them needs it.
    int m_material{};
    Section m_section;
    Section m_nextSection;
    // Where the next section begins, on the way through the tunnel.
    float m_border{};
    float m_travel{};
    float m_speed{2};
    float m_roll{};
    float m_rollSpeed{};
    float m_rollDirection{1};
    float m_bend{};
    float m_bendPhase{};
    float m_opening{};
    std::array<Shock, 4> m_shocks;
    size_t m_nextShock{};
    float m_lastOnset{};
    float m_lastDrop{};
    float m_time{};
};

} // namespace mirrie
