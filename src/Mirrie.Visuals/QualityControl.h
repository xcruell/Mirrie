#pragma once

#include "PictureTexture.h"

namespace mirrie
{

enum class Quality
{
    // As fine as the graphics card manages without dropping pictures.
    Automatic,
    // For laptops and quiet fans.
    Saving,
    High,
};

// Chooses the size that the stages work on. If the graphics card is too slow, the picture gets coarser
// instead of jerky.
class QualityControl
{
public:
    void Choose(Quality quality) noexcept;
    // For a picture that may take so many seconds, the graphics card has worked for busySeconds.
    void Watch(double seconds, double busySeconds) noexcept;

    // For a picture that is shown in this size.
    [[nodiscard]] PictureSize InnerSize(PictureSize shown) const noexcept;

private:
    Quality m_quality{Quality::Automatic};
    double m_share{1};
    double m_seconds{};
    double m_busySeconds{};
    int m_easyPeriods{};
};

} // namespace mirrie
