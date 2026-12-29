#include "SoundTrack.h"

#include <algorithm>
#include <cmath>

namespace mirrie
{

namespace
{

int64_t FrameAt(double seconds)
{
    return std::llround(seconds * SoundTrack::FrameRate);
}

} // namespace

void SoundTrack::Add(SoundPart part)
{
    m_parts.push_back(std::move(part));
}

std::optional<slipway::FileError> SoundTrack::StartNextPart()
{
    const SoundPart part = std::move(m_parts.front());
    m_parts.pop_front();
    if (part.song.empty())
    {
        m_decoder.reset();
        return std::nullopt;
    }
    if (!m_decoder || part.song != m_song)
    {
        slipway::Result<AudioDecoder> opened = AudioDecoder::Open(part.song, FrameRate);
        if (!opened.HasValue())
        {
            return opened.Error();
        }
        m_decoder = std::move(opened).Value();
        m_song = part.song;
    }
    // Somewhat after its start, if several parts are shorter than what is read at once.
    const int64_t late = std::max<int64_t>(m_place - FrameAt(part.videoSeconds), 0);
    return m_decoder->JumpTo(FrameAt(part.songSeconds) + late);
}

std::optional<slipway::FileError> SoundTrack::Read(std::span<float> samples)
{
    while (!samples.empty())
    {
        if (!m_parts.empty() && FrameAt(m_parts.front().videoSeconds) <= m_place)
        {
            if (const std::optional<slipway::FileError> error = StartNextPart())
            {
                return error;
            }
            continue;
        }
        size_t count = samples.size() / 2;
        if (!m_parts.empty())
        {
            count = std::min(count, static_cast<size_t>(FrameAt(m_parts.front().videoSeconds) - m_place));
        }
        const std::span<float> piece = samples.first(count * 2);
        size_t filled = 0;
        if (m_decoder)
        {
            const slipway::Result<size_t> read = m_decoder->Read(piece);
            if (!read.HasValue())
            {
                return read.Error();
            }
            filled = read.Value();
        }
        std::ranges::fill(piece.subspan(filled), 0.0f);
        m_place += static_cast<int64_t>(count);
        samples = samples.subspan(count * 2);
    }
    return std::nullopt;
}

} // namespace mirrie
