#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <vector>

#include "Analysis/SongAnalysis.h"
#include "PictureTexture.h"

namespace mirrie
{

// One large picture for the preview: small pictures in rows, and the course of the music below.
class Overview
{
public:
    Overview(PictureSize picture, UINT columns, UINT rows);

    void Place(UINT column, UINT row, const std::vector<uint32_t>& pixels);
    // Loudness, bass, the three kinds of onsets, the intensity and the drops. marks shows where the pictures
    // are from, in seconds.
    void DrawMusic(const SongAnalysis& song, double seconds, const std::vector<double>& marks);
    void Save(const std::filesystem::path& file) const;

private:
    void Fill(int left, int top, int right, int bottom, uint32_t color);

    PictureSize m_picture;
    PictureSize m_size;
    std::vector<uint32_t> m_pixels;
};

} // namespace mirrie
