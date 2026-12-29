#include "pch.h"
#include "Views/PictureView.h"

#include <microsoft.ui.xaml.media.dxinterop.h>

#include "Slipway/Composition/UiThread.h"

namespace mirrie
{

using namespace winrt::Microsoft::UI::Xaml;

namespace
{

constexpr const wchar_t* ErrorContext = L"Picture";

PictureThread::Events CreateEvents(Controls::SwapChainPanel const& panel, VideoRecording& video,
                                   slipway::Logger& logger, slipway::ErrorReporter& errors)
{
    const auto dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
    return {.created =
                [dispatcher, weakPanel = winrt::make_weak(panel),
                 &errors](wil::com_ptr<IDXGISwapChain1> pictures) {
                    slipway::PostToUiThread(dispatcher, [weakPanel, &errors, pictures = std::move(pictures)] {
                        errors.Guard(ErrorContext, [&] {
                            if (const auto target = weakPanel.get())
                            {
                                winrt::check_hresult(
                                    target.as<ISwapChainPanelNative>()->SetSwapChain(pictures.get()));
                            }
                        });
                    });
                },
            .log =
                [&logger](const std::wstring& text) {
                    logger.Write(slipway::LogLevel::Info, ErrorContext, text);
                },
            .failed = [&errors] { errors.ReportCurrentException(ErrorContext); },
            .recorded =
                [dispatcher, &video, &errors](std::shared_ptr<const Recording> recording) {
                    slipway::PostToUiThread(dispatcher, [&video, &errors, recording = std::move(recording)] {
                        errors.Guard(ErrorContext, [&] { video.Complete(recording); });
                    });
                },
            .notRecorded =
                [dispatcher, &video, &errors](std::filesystem::path file) {
                    slipway::PostToUiThread(dispatcher, [&video, &errors, file = std::move(file),
                                                         error = std::current_exception()] {
                        errors.Guard(ErrorContext, [&] {
                            video.Discard(file);
                            std::rethrow_exception(error);
                        });
                    });
                }};
}

} // namespace

PictureView::PictureView(const PlaybackViewModel& playback, const PictureViewModel& picture,
                         VideoRecording& video, slipway::Logger& logger, slipway::ErrorReporter& errors)
    : m_picture{picture}, m_errors{errors},
      m_thread{playback.Source(), CreateEvents(m_panel, video, logger, errors)}
{
    m_loaded = m_panel.Loaded(winrt::auto_revoke, [this](auto&&, auto&&) {
        m_errors.Guard(ErrorContext, [&] {
            // Also when the window is minimized or comes back.
            m_rootChanged = m_panel.XamlRoot().Changed(winrt::auto_revoke, [this](auto&&, auto&&) {
                m_errors.Guard(ErrorContext, [&] { TellVisibility(); });
            });
            TellVisibility();
        });
    });
    m_sizeChanged = m_panel.SizeChanged(
        winrt::auto_revoke, [this](auto&&, auto&&) { m_errors.Guard(ErrorContext, [&] { Place(); }); });
    m_scaleChanged = m_panel.CompositionScaleChanged(
        winrt::auto_revoke, [this](auto&&, auto&&) { m_errors.Guard(ErrorContext, [&] { Place(); }); });
    Update();
}

PictureView::~PictureView() = default;

FrameworkElement PictureView::Element() const
{
    return m_panel;
}

void PictureView::Show(bool isShown)
{
    m_isShown = isShown;
    m_panel.Visibility(isShown ? Visibility::Visible : Visibility::Collapsed);
    TellVisibility();
}

Variation PictureView::Shown() const
{
    return m_thread.Shown();
}

void PictureView::Record(std::filesystem::path file)
{
    m_thread.Record(std::move(file));
}

void PictureView::Update()
{
    m_thread.SetOptions(m_picture.Options());
}

void PictureView::Place()
{
    const float scaleX = m_panel.CompositionScaleX();
    const float scaleY = m_panel.CompositionScaleY();
    const auto pixels = [](double length, float scale) {
        return static_cast<UINT>(std::max(std::lround(length * scale), 0l));
    };
    m_thread.SetArea(
        {{pixels(m_panel.ActualWidth(), scaleX), pixels(m_panel.ActualHeight(), scaleY)}, scaleX, scaleY});
}

void PictureView::TellVisibility()
{
    const XamlRoot root = m_panel.XamlRoot();
    m_thread.SetVisible(m_isShown && root && root.IsHostVisible());
}

} // namespace mirrie
