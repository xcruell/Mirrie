#include "pch.h"
#include "Rendering/PictureThread.h"

#include "Slipway.Core/Platform/PerformanceCounter.h"

namespace mirrie
{

namespace
{

constexpr DXGI_FORMAT Format = DXGI_FORMAT_R8G8B8A8_UNORM;
constexpr UINT Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
// A graphics card that is lost more often than this will not come back.
constexpr int MostLosses = 5;
constexpr double SecondsToForgetLosses = 30;
constexpr double LongestPicture = 0.1;
constexpr DWORD LongestWait = 1000;

double Now()
{
    return static_cast<double>(slipway::CurrentCounter()) / static_cast<double>(slipway::CounterFrequency());
}

int64_t CounterAt(double seconds)
{
    return static_cast<int64_t>(seconds * static_cast<double>(slipway::CounterFrequency()));
}

wil::com_ptr<IDXGISwapChain2> CreateSwapChain(ID3D11Device* device, PictureSize size)
{
    wil::com_ptr<IDXGIAdapter> adapter;
    THROW_IF_FAILED(wil::com_query<IDXGIDevice>(device)->GetAdapter(adapter.put()));
    wil::com_ptr<IDXGIFactory2> factory;
    THROW_IF_FAILED(adapter->GetParent(IID_PPV_ARGS(factory.put())));
    const DXGI_SWAP_CHAIN_DESC1 description{.Width = size.width,
                                            .Height = size.height,
                                            .Format = Format,
                                            .SampleDesc = {1, 0},
                                            .BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT,
                                            .BufferCount = 2,
                                            .Scaling = DXGI_SCALING_STRETCH,
                                            .SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD,
                                            .AlphaMode = DXGI_ALPHA_MODE_IGNORE,
                                            .Flags = Flags};
    wil::com_ptr<IDXGISwapChain1> pictures;
    THROW_IF_FAILED(factory->CreateSwapChainForComposition(device, &description, nullptr, pictures.put()));
    return pictures.query<IDXGISwapChain2>();
}

} // namespace

PictureThread::Stage::Stage(PictureSize size)
    : graphics{GraphicsDevice::Create()}, pictures{CreateSwapChain(graphics.device.get(), size)},
      isReady{pictures->GetFrameLatencyWaitableObject()}, renderer{graphics}, timer{graphics}
{
    THROW_IF_FAILED(pictures->SetMaximumFrameLatency(1));
}

void PictureThread::Stage::Resize(const PictureArea& wanted)
{
    if (area == wanted)
    {
        return;
    }
    target.reset();
    graphics.context->ClearState();
    // Only then the old pictures are really gone.
    graphics.context->Flush();
    THROW_IF_FAILED(pictures->ResizeBuffers(0, wanted.size.width, wanted.size.height, Format, Flags));
    wil::com_ptr<ID3D11Texture2D> picture;
    THROW_IF_FAILED(pictures->GetBuffer(0, IID_PPV_ARGS(picture.put())));
    THROW_IF_FAILED(graphics.device->CreateRenderTargetView(picture.get(), nullptr, target.put()));
    // One pixel of the picture is one pixel of the screen.
    const DXGI_MATRIX_3X2_F matrix{._11 = 1 / wanted.scaleX, ._22 = 1 / wanted.scaleY};
    THROW_IF_FAILED(pictures->SetMatrixTransform(&matrix));
    area = wanted;
}

PictureThread::PictureThread(const Player& player, Events events)
    : m_player{player}, m_events{std::move(events)}
{
    m_thread = std::thread{[this] {
        try
        {
            Run();
        }
        catch (...)
        {
            m_events.failed();
        }
        m_stage.reset();
    }};
}

PictureThread::~PictureThread()
{
    m_isEnding = true;
    m_wake.SetEvent();
    m_thread.join();
}

void PictureThread::Change(const std::function<void(Order&)>& change)
{
    {
        const std::scoped_lock lock{m_lock};
        change(m_order);
    }
    Wake();
}

void PictureThread::SetArea(const PictureArea& area)
{
    Change([&](Order& order) { order.area = area; });
}

void PictureThread::SetOptions(const PictureOptions& options)
{
    Change([&](Order& order) { order.options = options; });
}

void PictureThread::SetVisible(bool isVisible)
{
    Change([&](Order& order) { order.isVisible = isVisible; });
}

void PictureThread::Record(std::filesystem::path file)
{
    Change([&](Order& order) { order.video = std::move(file); });
}

void PictureThread::Wake()
{
    m_hasNews = true;
    m_wake.SetEvent();
}

Variation PictureThread::Shown() const
{
    const std::scoped_lock lock{m_lock};
    return m_shown;
}

void PictureThread::Run()
{
    while (!m_isEnding)
    {
        if (m_hasNews.exchange(false))
        {
            m_afterglow.Renew();
        }
        Order order;
        {
            const std::scoped_lock lock{m_lock};
            order = m_order;
        }
        if (MayRest(order))
        {
            Rest();
            continue;
        }
        try
        {
            Draw(order);
        }
        catch (const wil::ResultException&)
        {
            Recover();
        }
    }
    StopVideo();
    Rest();
}

bool PictureThread::MayRest(const Order& order) const
{
    if (order.area.size.width == 0 || order.area.size.height == 0)
    {
        return true;
    }
    // A video goes on while the window is hidden, and also in silence.
    const bool isRecording = m_recording || order.video != m_video;
    return !isRecording && (!order.isVisible || (m_afterglow.IsDark() && !m_player.IsPlaying()));
}

void PictureThread::Rest()
{
    KeepScreenOn(false);
    if (m_work.pictures > 0)
    {
        const double seconds = std::max(m_lastTime - m_work.start, 0.001);
        const PictureSize inner = m_stage ? m_stage->innerSize : PictureSize{};
        m_events.log(
            std::format(L"{} pictures in {:.1f} s ({:.1f} per second), {:.2f} ms of the graphics card "
                        L"for each, last size {} x {}",
                        m_work.pictures, seconds, m_work.pictures / seconds,
                        m_work.busy * 1000 / m_work.pictures, inner.width, inner.height));
    }
    m_work = {};
    if (!m_isEnding)
    {
        m_wake.wait();
    }
}

void PictureThread::Draw(const Order& order)
{
    if (!m_stage)
    {
        m_stage.emplace(order.area.size);
        m_events.created(m_stage->pictures);
    }
    const HANDLE waits[]{m_stage->isReady.get(), m_wake.get()};
    const DWORD result = WaitForMultipleObjects(ARRAYSIZE(waits), waits, FALSE, LongestWait);
    THROW_LAST_ERROR_IF(result == WAIT_FAILED);
    if (result == WAIT_OBJECT_0 + 1)
    {
        // Something has changed.
        return;
    }
    DrawNext(order, Now());
}

void PictureThread::Direct(const PictureOptions& options)
{
    if (!m_director)
    {
        m_director.emplace(options.variation, options.direction);
    }
    else
    {
        m_director->Follow(options.variation);
        m_director->Allow(options.direction);
    }
    m_director->UseColors(options.colors);
    if (options.cover != m_cover)
    {
        m_cover = options.cover;
        // Every cover gets its own appearance.
        m_director->ShowCover(false);
        if (m_cover)
        {
            m_stage->renderer.SetCover(
                {static_cast<UINT>(m_cover->size.width), static_cast<UINT>(m_cover->size.height)},
                m_cover->pixels);
            m_director->ShowCover(true);
        }
    }
    if (options.images != m_images)
    {
        m_images = options.images;
        m_stage->renderer.SetImages(m_images ? m_images->size : PictureSize{},
                                    m_images ? std::span<const uint8_t>{m_images->pixels}
                                             : std::span<const uint8_t>{});
    }
}

void PictureThread::StopVideo()
{
    if (!m_recording)
    {
        return;
    }
    const auto end = wil::scope_exit([this] { m_recording.reset(); });
    try
    {
        m_events.recorded(std::make_shared<const Recording>(m_recording->Finish()));
    }
    catch (...)
    {
        m_events.notRecorded(m_video);
    }
}

void PictureThread::FollowVideo(const Order& order)
{
    if (order.video != m_video || (m_recording && m_recording->HasFailed()))
    {
        StopVideo();
    }
    if (order.video == m_video)
    {
        return;
    }
    m_video = order.video;
    if (!m_video.empty())
    {
        m_recording.emplace(m_video, m_stage->renderer, m_stage->graphics, m_stage->area.size);
    }
}

void PictureThread::Keep(const MusicFeatures& music, int64_t step, double place, bool isGuarded)
{
    m_recording->Keep({.style = m_director->Style(),
                       .values = m_values,
                       .music = music,
                       .light = m_afterglow.Light(),
                       .isGuarded = isGuarded,
                       .innerSize = m_stage->innerSize,
                       .shownSize = m_stage->area.size,
                       .cover = m_cover,
                       .images = m_images},
                      step, place);
}

void PictureThread::DrawNext(const Order& order, double now)
{
    if (m_work.pictures == 0)
    {
        m_work.start = now;
        m_lastTime = now;
    }
    const double passed = now - m_lastTime;
    m_lastTime = now;
    Direct(order.options);

    const double shown = m_clock.Next(now) - order.options.soundDelay;
    SongMoment moment = m_player.At(CounterAt(shown));
    if (auto song = m_player.SongWith(moment.song))
    {
        m_audibleSong = std::move(song);
    }
    moment.isMoving = moment.isMoving && m_audibleSong && m_audibleSong->number == moment.song;
    if (moment.song != m_song)
    {
        m_song = moment.song;
        m_music.StartSong();
    }
    // A video should lose nothing, even if its pictures come late.
    constexpr double PatienceForVideo = 1;
    const StepPlan steps =
        m_steps.Next(moment, passed, m_recording ? PatienceForVideo : StepTimer::UsualPatience);

    Stage& stage = *m_stage;
    if (!m_recording)
    {
        // Within a video, the picture stays as fine as it is.
        m_quality.Choose(order.options.quality);
    }
    stage.Resize(order.area);
    if (const PictureSize inner = m_quality.InnerSize(order.area.size); !(inner == stage.innerSize))
    {
        stage.renderer.SetSize(inner);
        stage.innerSize = inner;
    }
    stage.renderer.SetGuarded(order.options.isGuarded);
    m_afterglow.Pass(passed, moment.isMoving);
    stage.renderer.SetLight(m_afterglow.Light());
    FollowVideo(order);
    if (m_recording)
    {
        m_recording->Pass(moment, passed, m_audibleSong ? m_audibleSong->file.path : std::filesystem::path{});
    }
    stage.timer.Start();
    for (int step = 0; step < steps.count; ++step)
    {
        const double seconds = static_cast<double>(steps.first + step) / StepsPerSecond;
        const MusicFeatures music =
            moment.isMoving ? m_music.Next(m_audibleSong->features, seconds) : m_music.Rest();
        m_values = m_director->Step(music);
        order.options.effects.ApplyTo(m_values);
        stage.renderer.Step(m_director->Style(), m_values, music);
        if (m_recording)
        {
            Keep(music, steps.first + step, steps.place, order.options.isGuarded);
        }
    }
    stage.renderer.Show(stage.target.get(), stage.area.size, m_director->Between(m_values, steps.share),
                        steps.share, static_cast<float>(std::min(passed, LongestPicture)));
    if (m_recording)
    {
        m_recording->Film(stage.renderer);
    }
    stage.timer.Stop();
    THROW_IF_FAILED(stage.pictures->Present(1, 0));

    {
        const std::scoped_lock lock{m_lock};
        m_shown = m_director->Shown();
    }
    const double busy = stage.timer.Take();
    // Measured by the pace of the screen: at half of it, there would seem to be plenty of time.
    if (!m_recording)
    {
        m_quality.Watch(m_clock.Period(), busy);
    }
    m_work.busy += busy;
    ++m_work.pictures;
    KeepScreenOn(moment.isMoving);
}

void PictureThread::Recover()
{
    const HRESULT error = wil::ResultFromCaughtException();
    const HRESULT removed = m_stage ? m_stage->graphics.device->GetDeviceRemovedReason() : S_OK;
    if (!GraphicsDevice::IsLost(error) && !GraphicsDevice::IsLost(removed))
    {
        throw;
    }
    const double now = Now();
    m_losses = now - m_lastLoss < SecondsToForgetLosses ? m_losses + 1 : 1;
    m_lastLoss = now;
    if (m_losses > MostLosses)
    {
        throw;
    }
    m_events.log(std::format(L"The graphics card was lost (0x{:08X}) and is set up again",
                             static_cast<uint32_t>(FAILED(removed) ? removed : error)));
    StopVideo();
    m_stage.reset();
    m_cover = nullptr;
    m_images = nullptr;
}

void PictureThread::KeepScreenOn(bool isMoving)
{
    if (isMoving != m_keepsScreenOn)
    {
        m_keepsScreenOn = isMoving;
        const EXECUTION_STATE wanted =
            isMoving ? ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED : ES_CONTINUOUS;
        THROW_LAST_ERROR_IF(SetThreadExecutionState(wanted) == 0);
    }
}

} // namespace mirrie
