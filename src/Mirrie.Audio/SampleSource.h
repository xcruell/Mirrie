#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "Slipway.Core/Domain/Result.h"

namespace mirrie
{

// An opened music file that delivers pairs of left and right, at a rate of its own.
class SampleSource
{
public:
    virtual ~SampleSource() = default;

    [[nodiscard]] virtual int FrameRate() const noexcept = 0;
    // In frames. As the file claims, which may be a little wrong.
    [[nodiscard]] virtual int64_t Length() const noexcept = 0;
    // Fills samples from the start and returns how many were filled. Less than all only at the end.
    [[nodiscard]] virtual slipway::Result<size_t> Read(std::span<float> samples) = 0;
    // The next samples come from here, counted in frames from 0 to the length.
    [[nodiscard]] virtual std::optional<slipway::FileError> JumpTo(int64_t frame) = 0;
};

} // namespace mirrie
