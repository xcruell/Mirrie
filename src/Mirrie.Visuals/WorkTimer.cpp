#include "WorkTimer.h"

#include <wil/result.h>

namespace mirrie
{

WorkTimer::WorkTimer(GraphicsDevice graphics) : m_graphics{std::move(graphics)}
{
    const auto create = [&](D3D11_QUERY kind, wil::com_ptr<ID3D11Query>& query) {
        const CD3D11_QUERY_DESC description{kind};
        THROW_IF_FAILED(m_graphics.device->CreateQuery(&description, query.put()));
    };
    for (Measurement& measurement : m_measurements)
    {
        create(D3D11_QUERY_TIMESTAMP_DISJOINT, measurement.clock);
        create(D3D11_QUERY_TIMESTAMP, measurement.start);
        create(D3D11_QUERY_TIMESTAMP, measurement.end);
    }
}

void WorkTimer::Start()
{
    // If the graphics card is that far behind, its older answers say enough.
    m_isMeasuring = m_waiting < m_measurements.size();
    if (m_isMeasuring)
    {
        m_graphics.context->Begin(m_measurements[m_next].clock.get());
        m_graphics.context->End(m_measurements[m_next].start.get());
    }
}

void WorkTimer::Stop()
{
    if (m_isMeasuring)
    {
        m_graphics.context->End(m_measurements[m_next].end.get());
        m_graphics.context->End(m_measurements[m_next].clock.get());
        m_next = (m_next + 1) % m_measurements.size();
        ++m_waiting;
    }
}

double WorkTimer::Take()
{
    double seconds = 0;
    while (m_waiting > 0)
    {
        const Measurement& oldest =
            m_measurements[(m_next + m_measurements.size() - m_waiting) % m_measurements.size()];
        const auto read = [&](const wil::com_ptr<ID3D11Query>& query, auto& value) {
            const HRESULT result = m_graphics.context->GetData(query.get(), &value, sizeof(value),
                                                               D3D11_ASYNC_GETDATA_DONOTFLUSH);
            THROW_IF_FAILED(result);
            return result == S_OK;
        };
        D3D11_QUERY_DATA_TIMESTAMP_DISJOINT clock{};
        UINT64 start = 0;
        UINT64 end = 0;
        if (!read(oldest.clock, clock) || !read(oldest.start, start) || !read(oldest.end, end))
        {
            break;
        }
        --m_waiting;
        // Otherwise the card has changed its speed in between.
        if (!clock.Disjoint && clock.Frequency > 0)
        {
            seconds += static_cast<double>(end - start) / static_cast<double>(clock.Frequency);
        }
    }
    return seconds;
}

} // namespace mirrie
