#pragma once

#include "Styles/SeededRandom.h"
#include "Styles/SongColors.h"
#include "Styles/Stroke.h"
#include "Styles/Variation.h"

namespace mirrie
{

enum class ChangePace
{
    Rare,
    Normal,
    Often,
};

// What the user allows the director to do.
struct Direction
{
    // Goes over to another style at fitting places of the song.
    bool changesStyle{true};
    ChangePace pace{ChangePace::Normal};
    // Otherwise in the order of the list.
    bool isShuffled{true};

    bool operator==(const Direction&) const = default;
};

// Decides what the music may do to the picture: a calm verse gets few strokes, the tension rises until the
// drop, everything tips over, and then the picture catches its breath. Also joins two styles, and passes from
// one to the next. The same variation, direction and music always lead to the same values.
class Director
{
public:
    explicit Director(const Variation& variation, const Direction& direction = {});

    // By the user. Another style or seed takes over the picture from the present one.
    void Follow(const Variation& variation);
    void Allow(const Direction& direction) noexcept;
    // Instead of the ones the style chooses. The picture turns into them softly.
    void UseColors(const std::optional<SongColors>& colors) noexcept;
    // Lets the cover of the song appear in a moment, and now and then later on, until it is told otherwise.
    void ShowCover(bool isShown) noexcept;

    [[nodiscard]] StageValues Step(const MusicFeatures& music);
    // For a picture on the way to the last step, as StyleRules::Between.
    [[nodiscard]] StageValues Between(const StageValues& values, float share) const;

    // Of the last step.
    [[nodiscard]] StyleId Style() const noexcept;
    // Leads to the present picture, whatever has changed by itself.
    [[nodiscard]] Variation Shown() const noexcept;

private:
    // Everything that is known about the tension.
    [[nodiscard]] MusicFeatures Emphasize(const MusicFeatures& music) noexcept;
    [[nodiscard]] float TripFor(const MusicFeatures& music) const noexcept;
    [[nodiscard]] bool IsTimeToChange(const MusicFeatures& music, bool isDropping) noexcept;
    void ChangeStyle();
    void Recolor(StageValues& values, bool isDropping) noexcept;
    [[nodiscard]] float StepCover(const MusicFeatures& music) noexcept;
    void Show(const Variation& variation);

    Variation m_variation;
    Direction m_direction;
    SeededRandom m_random;
    // What is visible. Its companion is chosen, if there is one.
    Variation m_shown;
    // Not again so soon.
    std::optional<StyleId> m_styleBefore;
    std::unique_ptr<StyleRules> m_rules;
    std::unique_ptr<StyleRules> m_companion;
    float m_secondsShown{};
    // How much of the style before is left.
    float m_morph{};
    // How spent the picture is after a climax.
    float m_breath{};
    Course m_course{Course::Calm};
    Stroke m_drop;
    Stroke m_mid;
    double m_lastBeat{};
    std::optional<SongColors> m_colors;
    // On the way to them.
    SongColors m_shownColors{};
    float m_colorShare{};
    size_t m_colorTurn{};
    bool m_mayShowCover{};
    // Until the cover appears again.
    float m_coverPause{};
    // Of its appearance.
    float m_coverSeconds{};
    bool m_isCoverShown{};
};

} // namespace mirrie
