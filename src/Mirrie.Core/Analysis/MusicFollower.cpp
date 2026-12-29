#include "Analysis/MusicFollower.h"

#include <algorithm>

#include "Styles/StageValues.h"

namespace mirrie
{

namespace
{

constexpr float StepSeconds = 1.0f / StepsPerSecond;
constexpr float SecondsToAnalysis = 2;
constexpr float SecondsToReturn = 0.25f;
constexpr float SecondsToFade = 3;
// So much a picture always gets. Without any music, some styles would seem to stand still.
constexpr float LeastMovement = 0.25f;

} // namespace

void MusicFollower::StartSong() noexcept
{
    m_analysisShare = 0;
}

MusicFeatures MusicFollower::Next(const SongFeatures& song, double seconds) noexcept
{
    m_presence = std::min(m_presence + StepSeconds / SecondsToReturn, 1.0f);
    const auto analysis = song.Analysis();
    if (analysis)
    {
        m_analysisShare = std::min(m_analysisShare + StepSeconds / SecondsToAnalysis, 1.0f);
    }
    // Right after a jump nothing may be decoded yet.
    const MusicFeatures live = m_analysisShare < 1 ? song.Live(seconds).value_or(m_last) : MusicFeatures{};
    m_last = analysis ? Mix(live, analysis->At(seconds), m_analysisShare) : live;
    return Quieten();
}

MusicFeatures MusicFollower::Rest() noexcept
{
    m_presence = std::max(m_presence - StepSeconds / SecondsToFade, 0.0f);
    return Quieten();
}

MusicFeatures MusicFollower::Quieten() const noexcept
{
    MusicFeatures silence;
    // These say what kind of music it is, not how much of it there is.
    silence.tempo = m_last.tempo;
    silence.beat = m_last.beat;
    silence.brightness = m_last.brightness;
    silence.pitches = m_last.pitches;
    MusicFeatures quiet = Mix(silence, m_last, m_presence);
    for (float* const value : {&quiet.mid, &quiet.loudness, &quiet.longLoudness})
    {
        *value = std::max(*value, LeastMovement);
    }
    return quiet;
}

} // namespace mirrie
