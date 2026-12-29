#include "Styles/Director.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace mirrie
{

namespace
{

constexpr float StepSeconds = 1.0f / StepsPerSecond;
// How long the old picture lives on in the new style.
constexpr float MorphSeconds = 3.2f;
// Below that, the beat is only a guess.
constexpr float SureBeat = 0.4f;

float ShortestShow(ChangePace pace) noexcept
{
    switch (pace)
    {
    case ChangePace::Rare:
        return 120;
    case ChangePace::Often:
        return 28;
    default:
        return 60;
    }
}

} // namespace

Director::Director(const Variation& variation, const Direction& direction)
    : m_variation{variation}, m_direction{direction}, m_random{variation.seed}
{
    Show(variation);
    m_morph = 0;
}

void Director::Show(const Variation& variation)
{
    const std::optional<StyleId> companion = CompanionOf(variation);
    m_rules = StyleWith(variation.style).createRules(variation.seed);
    m_companion = companion ? StyleWith(*companion).createRules(variation.seed + 1) : nullptr;
    m_shown = variation;
    m_shown.mixing = companion ? Mixing::Chosen : Mixing::Never;
    m_shown.companion = companion.value_or(variation.companion);
    m_secondsShown = 0;
    m_morph = 1;
}

void Director::Follow(const Variation& variation)
{
    const bool isOther = variation.style != m_variation.style || variation.seed != m_variation.seed ||
                         variation.request != m_variation.request ||
                         CompanionOf(variation) != CompanionOf(m_variation);
    m_variation = variation;
    if (isOther)
    {
        m_random = SeededRandom{variation.seed};
        m_styleBefore.reset();
        Show(variation);
    }
}

void Director::Allow(const Direction& direction) noexcept
{
    m_direction = direction;
}

StyleId Director::Style() const noexcept
{
    return m_shown.style;
}

Variation Director::Shown() const noexcept
{
    Variation shown = m_shown;
    shown.trip = m_variation.trip;
    return shown;
}

void Director::UseColors(const std::optional<SongColors>& colors) noexcept
{
    if (colors && m_colorShare == 0)
    {
        m_shownColors = *colors;
    }
    m_colors = colors;
}

void Director::ShowCover(bool isShown) noexcept
{
    constexpr float SecondsUntilCover = 1.5f;
    m_mayShowCover = isShown;
    m_coverPause = SecondsUntilCover;
}

void Director::Recolor(StageValues& values, bool isDropping) noexcept
{
    constexpr float FadeSeconds = 1.5f;
    constexpr float Share = StepSeconds / FadeSeconds;
    m_colorShare = std::clamp(m_colorShare + (m_colors ? Share : -Share), 0.0f, 1.0f);
    if (m_colorShare == 0)
    {
        return;
    }
    if (isDropping)
    {
        // The same colors, but each in another role.
        ++m_colorTurn;
    }
    for (size_t index = 0; index < values.palette.size(); ++index)
    {
        // The first and the last one are the dark and the light.
        const bool isColor = index > 0 && index < 4;
        const size_t role = isColor ? 1 + (index - 1 + m_colorTurn) % 3 : index;
        for (size_t part = 0; part < 3; ++part)
        {
            float& shown = m_shownColors[index][part];
            if (m_colors)
            {
                shown = std::lerp(shown, (*m_colors)[role][part], Share * 2);
            }
            values.palette[index][part] = std::lerp(values.palette[index][part], shown, m_colorShare);
        }
    }
}

float Director::StepCover(const MusicFeatures& music) noexcept
{
    constexpr float RiseSeconds = 0.8f;
    constexpr float ShownSeconds = 2.6f;
    constexpr float UsualPause = 75;
    if (m_isCoverShown)
    {
        m_coverSeconds += StepSeconds;
        if (m_coverSeconds > ShownSeconds || !m_mayShowCover)
        {
            // From now on, it is only material for the style.
            m_isCoverShown = false;
            m_coverPause = UsualPause;
            m_morph = std::max(m_morph, 0.8f);
            return 0;
        }
        return std::min(m_coverSeconds / RiseSeconds, 1.0f);
    }
    m_coverPause = std::max(m_coverPause - StepSeconds, 0.0f);
    // At a drop, the picture has something better to do.
    if (m_mayShowCover && m_coverPause == 0 && m_morph == 0 && music.drop == 0 && music.buildUp < 0.3f)
    {
        m_isCoverShown = true;
        m_coverSeconds = 0;
    }
    return 0;
}

MusicFeatures Director::Emphasize(const MusicFeatures& music) noexcept
{
    if (m_course == Course::Climax && music.course != Course::Climax)
    {
        m_breath = 1;
    }
    m_breath *= std::exp(-StepSeconds / 4);
    // In a calm part only the first beat of a bar counts, so that a climax can still be larger.
    const float tension = std::clamp(music.intensity + 0.5f * music.buildUp + music.drop, 0.0f, 1.0f);
    float weight = std::lerp(0.4f, 1.0f, tension);
    if (music.beatConfidence > SureBeat && std::fmod(music.beat, 4.0) >= 1)
    {
        weight *= std::lerp(0.5f, 1.0f, tension);
    }
    weight *= 1 - 0.5f * m_breath;
    MusicFeatures emphasized = music;
    emphasized.lowOnset *= weight;
    emphasized.midOnset *= weight;
    emphasized.highOnset *= std::lerp(weight, 1.0f, 0.5f);
    return emphasized;
}

float Director::TripFor(const MusicFeatures& music) const noexcept
{
    const float tension = 0.75f + 0.3f * music.intensity + 0.25f * music.buildUp + 0.5f * music.drop;
    return std::clamp(m_variation.trip * tension * (1 - 0.35f * m_breath), Variation::CalmestTrip,
                      Variation::WildestTrip);
}

bool Director::IsTimeToChange(const MusicFeatures& music, bool isDropping) noexcept
{
    const bool isStriking = m_mid.Follow(music.midOnset) > 0;
    const bool isOtherCourse = music.course != m_course && music.course != Course::BuildUp;
    m_course = music.course;
    const bool isNewBar =
        music.beatConfidence > SureBeat && std::floor(music.beat / 4) != std::floor(m_lastBeat / 4);
    m_lastBeat = music.beat;
    const float shortest = ShortestShow(m_direction.pace);
    if (!m_direction.changesStyle || m_secondsShown < shortest)
    {
        return false;
    }
    if (isDropping || isOtherCourse)
    {
        return true;
    }
    // The next great moment is worth waiting for.
    constexpr float WorthWaiting = 20;
    if (music.secondsToDrop > 0 && music.secondsToDrop < WorthWaiting)
    {
        return false;
    }
    return (m_secondsShown > shortest * 1.5f && (isNewBar || isStriking)) || m_secondsShown > shortest * 2;
}

void Director::ChangeStyle()
{
    const std::span<const mirrie::Style> styles = AllStyles();
    const auto present = std::ranges::find(styles, m_shown.style, &mirrie::Style::id) - styles.begin();
    StyleId next = styles[(static_cast<size_t>(present) + 1) % styles.size()].id;
    if (m_direction.isShuffled)
    {
        std::vector<StyleId> others;
        for (const mirrie::Style& style : styles)
        {
            if (style.id != m_shown.style && style.id != m_styleBefore)
            {
                others.push_back(style.id);
            }
        }
        next = others[static_cast<size_t>(m_random.Whole(0, static_cast<int>(others.size()) - 1))];
    }
    m_styleBefore = m_shown.style;
    Variation variation = m_variation;
    variation.style = next;
    variation.seed = m_random.Next();
    Show(variation);
}

StageValues Director::Step(const MusicFeatures& music)
{
    m_secondsShown += StepSeconds;
    const MusicFeatures emphasized = Emphasize(music);
    const bool isDropping = m_drop.Follow(music.drop) > 0;
    if (IsTimeToChange(music, isDropping))
    {
        ChangeStyle();
    }
    const float trip = TripFor(music);
    StageValues values = m_rules->Step(emphasized, trip);
    if (m_companion)
    {
        m_companion->AddTo(values, m_companion->Step(emphasized, trip));
    }
    Recolor(values, isDropping);
    m_morph = std::max(m_morph - StepSeconds / MorphSeconds, 0.0f);
    values.cover = StepCover(music);
    values.morph = m_morph;

    // Holds its breath right before a drop that is known.
    constexpr float HeldSeconds = 0.7f;
    if (music.secondsToDrop > 0 && music.secondsToDrop < HeldSeconds)
    {
        const float held = 1 - music.secondsToDrop / HeldSeconds;
        values.saturation *= 1 - 0.45f * held;
        values.glow *= 1 - 0.6f * held;
        values.particleShare *= 1 - 0.7f * held;
    }
    return values;
}

StageValues Director::Between(const StageValues& values, float share) const
{
    return m_rules->Between(values, share);
}

} // namespace mirrie
