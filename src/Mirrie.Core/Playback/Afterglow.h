#pragma once

namespace mirrie
{

// What becomes of the light when the music stops: the picture goes on for a while, fades into the dark, and
// only there it may stand still. Belongs to the thread that draws.
class Afterglow
{
public:
    // The user has changed something and wants to see it.
    void Renew() noexcept;
    // One call for each picture. passed is the time in seconds since the last one.
    void Pass(double passed, bool isMoving) noexcept;

    // From 0 to 1.
    [[nodiscard]] float Light() const noexcept;
    [[nodiscard]] bool IsDark() const noexcept;

private:
    double m_secondsLeft{};
    double m_light{};
};

} // namespace mirrie
