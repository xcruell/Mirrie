#pragma once

namespace mirrie
{

// When the next picture appears on the screen, in seconds. The moments at which the drawing thread wakes up
// vary a little, and without this the movement would tremble with them.
class PictureClock
{
public:
    // One call for each picture, with the present time.
    [[nodiscard]] double Next(double now) noexcept;
    // How long the screen shows a picture, in seconds, even if pictures come too late for that.
    [[nodiscard]] double Period() const noexcept;

private:
    double m_period{1.0 / 60};
    double m_now{};
    double m_shown{};
};

} // namespace mirrie
