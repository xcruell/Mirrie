#pragma once

#include "Styles/Palette.h"
#include "Styles/SeededRandom.h"
#include "Styles/StyleCatalog.h"

namespace mirrie
{

// Liquid metal and ink, filmed by a restless camera. Pieces of the last shot hang and slide along with the
// movement of the new one, like wet paint, so every cut first tears the picture apart.
class LiquidCrystalRules : public StyleRules
{
public:
    explicit LiquidCrystalRules(uint64_t seed);

    [[nodiscard]] StageValues Step(const MusicFeatures& music, float trip) override;
    [[nodiscard]] StageValues Between(const StageValues& values, float share) const override;
    void AddTo(StageValues& picture, const StageValues& own) const override;

private:
    // What the camera sees and does until the next cut.
    struct Shot
    {
        float seed{};
        float scale{};
        float warp{};
        // The movement of the camera, for each second.
        float panX{};
        float panY{};
        float zoom{};
        float turn{};
        // Between round drops and sharp folds.
        float folding{};
    };

    [[nodiscard]] Shot ChooseShot();
    [[nodiscard]] bool IsTimeToCut(const MusicFeatures& music) noexcept;

    SeededRandom m_random;
    Palette m_palette;
    Shot m_shot;
    float m_shotSeconds{};
    float m_longestShot{};
    // How broken the picture is. Jumps up with a cut and heals slowly.
    float m_damage{};
    float m_panX{};
    float m_panY{};
    float m_size{1};
    float m_zoom{};
    float m_angle{};
    float m_pulse{};
    float m_time{};
    float m_lastDrop{};
    float m_lastOnset{};
};

} // namespace mirrie
