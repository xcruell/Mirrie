#pragma once

#include <array>

#include "GraphicsDevice.h"

namespace mirrie
{

// Measures how long the graphics card works on a picture. The answer comes a few pictures later, so that
// nobody has to wait for it.
class WorkTimer
{
public:
    explicit WorkTimer(GraphicsDevice graphics);

    void Start();
    void Stop();
    // In seconds, of all pictures whose answers have arrived since the last call.
    [[nodiscard]] double Take();

private:
    struct Measurement
    {
        wil::com_ptr<ID3D11Query> clock;
        wil::com_ptr<ID3D11Query> start;
        wil::com_ptr<ID3D11Query> end;
    };

    GraphicsDevice m_graphics;
    std::array<Measurement, 6> m_measurements;
    size_t m_next{};
    size_t m_waiting{};
    bool m_isMeasuring{};
};

} // namespace mirrie
