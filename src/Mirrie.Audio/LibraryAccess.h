#pragma once

#include "MusicFile.h"

namespace mirrie
{

// The functions through which dr_libs reads a MusicFile. Its three libraries have the same ones, each with
// its own names for the types.

template <typename Seek> int PlaceToSeekFrom(Seek from) noexcept
{
    static_assert(static_cast<int>(Seek{}) == 0);
    constexpr int Places[]{SEEK_SET, SEEK_CUR, SEEK_END};
    return Places[static_cast<int>(from)];
}

inline size_t ReadFrom(void* file, void* target, size_t bytes) noexcept
{
    return static_cast<MusicFile*>(file)->Read(target, bytes);
}

template <typename Bool, typename Seek> Bool SeekIn(void* file, int offset, Seek from) noexcept
{
    return static_cast<MusicFile*>(file)->Seek(offset, PlaceToSeekFrom(from)) ? 1 : 0;
}

template <typename Bool, typename Place> Bool PlaceIn(void* file, Place* place) noexcept
{
    *place = static_cast<MusicFile*>(file)->Place();
    return *place >= 0 ? 1 : 0;
}

} // namespace mirrie
