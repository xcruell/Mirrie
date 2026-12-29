#pragma once

#include "Styles/Drift.h"
#include "Styles/Palette.h"
#include "Styles/Stroke.h"
#include "Styles/StyleCatalog.h"

namespace mirrie
{

// Real datamoshing, as with videos whose key pictures were removed: at a cut, the old image stays, and only
// the movement of the new one arrives. Its shapes drag the wrong colors along until they show themselves.
// Takes the images of the user, the cover of the song, or colors of its own.
class DatamoshRules : public StyleRules
{
public:
    explicit DatamoshRules(uint64_t seed);

    [[nodiscard]] StageValues Step(const MusicFeatures& music, float trip) override;
    [[nodiscard]] StageValues Between(const StageValues& values, float share) const override;
    void AddTo(StageValues& picture, const StageValues& own) const override;

private:
    // What the camera does until the next cut, for each second.
    struct Shot
    {
        float panX{};
        float panY{};
        float zoom{};
        float turn{};
        float bend{};
    };

    [[nodiscard]] Shot ChooseShot();
    void Cut();

    SeededRandom m_random;
    Palette m_palette;
    Shot m_shot;
    Stroke m_low;
    Stroke m_mid;
    Stroke m_drop;
    float m_image{};
    float m_shotSeconds{};
    float m_longestShot{};
    // How much only the movement of the present image counts.
    float m_mosh{};
    float m_push{};
    float m_size{1};
    float m_x{};
    float m_y{};
    float m_time{};
    float m_grid{};
    // What the source had one step before, and what it has now.
    decltype(StageValues::source) m_before{};
    decltype(StageValues::source) m_now{};
};

} // namespace mirrie
