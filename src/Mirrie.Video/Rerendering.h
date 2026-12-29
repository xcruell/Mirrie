#pragma once

#include <functional>
#include <stop_token>

#include "LiveRecording.h"

namespace mirrie
{

// Draws a recording once more, picture by picture, as slowly as it takes. The video shows the same shapes and
// colors as the one that was made live, but none of its pictures is missing. Uses a graphics card of its
// own, so that the program can go on meanwhile. progress gets a share from 0 to 1. Returns false if it was
// stopped, and leaves a file that is not complete. Throws what went wrong. Needs COM on the calling thread.
[[nodiscard]] bool RenderAgain(const Recording& recording, const std::filesystem::path& file,
                               const std::function<void(double share)>& progress, std::stop_token stop);

} // namespace mirrie
