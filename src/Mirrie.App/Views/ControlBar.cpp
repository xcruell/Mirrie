#include "pch.h"
#include "Views/ControlBar.h"

#include "Language/Texts.h"
#include "Slipway/Controls/PanelFlyout.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Themes/ThemeResource.h"
#include "Themes/Icons.h"
#include "Views/PicturePanels.h"

namespace mirrie
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using winrt::Windows::Foundation::IInspectable;

namespace
{

constexpr const wchar_t* ErrorContext = L"Control bar";
constexpr std::chrono::milliseconds TimeBetweenUpdates{200};
constexpr double SecondsPerKey = 5;

void Name(UIElement const& element, const wchar_t* name, const wchar_t* hint)
{
    Automation::AutomationProperties::SetName(element, name);
    ToolTipService::SetToolTip(element, winrt::box_value(winrt::hstring{hint}));
}

std::wstring ClockText(double time)
{
    const auto seconds = static_cast<long long>(time);
    const long long hours = seconds / 3600;
    const long long minutes = seconds / 60 % 60;
    return hours > 0 ? std::format(L"{}:{:02}:{:02}", hours, minutes, seconds % 60)
                     : std::format(L"{}:{:02}", minutes, seconds % 60);
}

} // namespace

ControlBar::ControlBar(PlaybackViewModel& playback, PictureViewModel& picture, slipway::IconProvider& icons,
                       slipway::ErrorReporter& errors, QueuePanel::Actions queueActions)
    : m_playback{playback}, m_picture{picture}, m_icons{icons}, m_errors{errors}
{
    const Texts& texts = CurrentTexts();
    CreatePlay();
    CreatePlace();
    CreatePanels(std::move(queueActions));
    const auto buttonStyle = slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"ControlButtonStyle");
    for (const Button& button : {m_previous, m_next, m_dice, m_record, m_fullScreen})
    {
        button.Style(buttonStyle);
    }
    m_volumeIcon = slipway::CreateIcon(m_icons.Get(Icon::Volume), L"ToolbarIconSize");
    m_tripPanel =
        CreateSmallSlider(m_trip, slipway::CreateIcon(m_icons.Get(Icon::Trip), L"ToolbarIconSize"), L"Trip",
                          std::format(L"Trip: {}", texts.tripHint()).c_str(), [this](double value) {
                              m_picture.Change([value](PictureSettings& chosen) {
                                  chosen.trip = static_cast<float>(value / 100);
                              });
                          });
    m_volumePanel = CreateSmallSlider(m_volume, m_volumeIcon, texts.volume(), texts.volume(),
                                      [this](double value) { m_playback.SetVolume(value / 100); });

    Grid row;
    row.ColumnSpacing(slipway::ThemeResource<double>(L"ControlBarSpacing"));
    int column = 0;
    for (const FrameworkElement& element : std::initializer_list<FrameworkElement>{
             m_previous, m_play, m_next, m_place, m_time, m_style, m_dice, m_variations, m_tripPanel,
             m_volumePanel, m_queue, m_record, m_fullScreen})
    {
        ColumnDefinition definition;
        definition.Width({1, element == m_place ? GridUnitType::Star : GridUnitType::Auto});
        row.ColumnDefinitions().Append(definition);
        Grid::SetColumn(element, column++);
        row.Children().Append(element);
    }
    m_bar.Style(slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"ControlBarStyle"));
    m_bar.Child(row);
    m_bar.SizeChanged([this](auto&&, SizeChangedEventArgs const& args) {
        m_errors.Guard(ErrorContext, [&] { FitInto(args.NewSize().Width); });
    });

    m_timer = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread().CreateTimer();
    m_timer.Interval(TimeBetweenUpdates);
    m_timer.Tick([this](auto&&, auto&&) { m_errors.Guard(ErrorContext, [&] { ShowTime(); }); });
    Update();
}

ControlBar::~ControlBar()
{
    m_timer.Stop();
}

FrameworkElement ControlBar::Element() const
{
    return m_bar;
}

const Button& ControlBar::PreviousButton() const noexcept
{
    return m_previous;
}

const Button& ControlBar::NextButton() const noexcept
{
    return m_next;
}

const Button& ControlBar::DiceButton() const noexcept
{
    return m_dice;
}

const Button& ControlBar::RecordButton() const noexcept
{
    return m_record;
}

const Button& ControlBar::FullScreenButton() const noexcept
{
    return m_fullScreen;
}

void ControlBar::CreatePlay()
{
    m_play.Style(slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"PlayButtonStyle"));
    m_playIcon = slipway::CreateIcon(m_icons.Get(Icon::Play), L"PlayIconSize");
    m_play.Content(m_playIcon);
    m_play.Click(
        [this](auto&&, auto&&) { m_errors.Guard(ErrorContext, [&] { m_playback.TogglePlaying(); }); });
}

void ControlBar::CreatePlace()
{
    Automation::AutomationProperties::SetName(m_place, CurrentTexts().position());
    m_place.VerticalAlignment(VerticalAlignment::Center);
    m_place.IsThumbToolTipEnabled(false);
    m_place.StepFrequency(0.1);
    m_place.SmallChange(SecondsPerKey);
    m_place.LargeChange(SecondsPerKey * 4);
    m_place.ValueChanged([this](auto&&, Primitives::RangeBaseValueChangedEventArgs const& args) {
        m_errors.Guard(ErrorContext, [&] {
            if (!m_isUpdating)
            {
                m_playback.JumpTo(args.NewValue());
            }
        });
    });
    m_time = slipway::CreateText({}, L"SongTimeStyle");
}

void ControlBar::CreatePanels(QueuePanel::Actions queueActions)
{
    const Texts& texts = CurrentTexts();
    const auto create = [this](const wchar_t* name, slipway::IconName icon, Flyout const& panel) {
        return slipway::CreatePanelButton(name, m_icons.Get(icon), L"ControlButtonStyle", panel);
    };
    m_style = create(texts.style(), Icon::Style,
                     slipway::CreatePanelFlyout(
                         [this](Flyout const& panel) {
                             const StackPanel content;
                             AddStyleChoices(content, m_picture, m_errors);
                             panel.Content(content);
                         },
                         ErrorContext, m_errors));
    m_variations = create(texts.variations(), Icon::Remember,
                          slipway::CreatePanelFlyout(
                              [this](Flyout const& panel) {
                                  panel.Content(CreateVariationsPanel(m_picture, m_icons, m_errors));
                              },
                              ErrorContext, m_errors));
    const Flyout queue = slipway::CreatePanelFlyout(
        [this, queueActions = std::move(queueActions)](Flyout const& panel) {
            m_queuePanel = std::make_unique<QueuePanel>(m_playback, m_icons, m_errors, queueActions);
            panel.Content(m_queuePanel->Element());
        },
        ErrorContext, m_errors);
    m_queueClosed = queue.Closed(winrt::auto_revoke, [this](IInspectable const& sender, auto&&) {
        m_errors.Guard(ErrorContext, [&] {
            sender.as<Flyout>().Content(nullptr);
            m_queuePanel.reset();
        });
    });
    m_queue = create(texts.queue(), Icon::Queue, queue);
}

void ControlBar::FitInto(double width) const
{
    const auto show = [width](FrameworkElement const& element, const wchar_t* leastWidth) {
        element.Visibility(width < slipway::ThemeResource<double>(leastWidth) ? Visibility::Collapsed
                                                                              : Visibility::Visible);
    };
    show(m_tripPanel, L"ControlBarWidthForTrip");
    show(m_volumePanel, L"ControlBarWidthForVolume");
}

StackPanel ControlBar::CreateSmallSlider(Slider const& slider, Image const& icon, const wchar_t* name,
                                         const wchar_t* hint, std::function<void(double value)> changed)
{
    slider.Width(slipway::ThemeResource<double>(L"SmallSliderWidth"));
    slider.VerticalAlignment(VerticalAlignment::Center);
    slider.Maximum(100);
    slider.IsThumbToolTipEnabled(false);
    slider.ValueChanged(
        [this, changed = std::move(changed)](auto&&, Primitives::RangeBaseValueChangedEventArgs const& args) {
            m_errors.Guard(ErrorContext, [&] {
                if (!m_isUpdating)
                {
                    changed(args.NewValue());
                }
            });
        });
    Automation::AutomationProperties::SetName(slider, name);
    StackPanel panel;
    panel.Orientation(Orientation::Horizontal);
    panel.Spacing(slipway::ThemeResource<double>(L"SmallSliderSpacing"));
    panel.Children().Append(icon);
    panel.Children().Append(slider);
    ToolTipService::SetToolTip(panel, winrt::box_value(winrt::hstring{hint}));
    return panel;
}

void ControlBar::Update()
{
    const Texts& texts = CurrentTexts();
    const bool isPlaying = m_playback.IsPlaying();
    m_playIcon.Source(m_icons.Get(isPlaying ? Icon::Pause : Icon::Play));
    const wchar_t* const play = isPlaying ? texts.pause() : texts.play();
    Name(m_play, play, play);
    m_volumeIcon.Source(m_icons.Get(m_playback.Volume() > 0 ? Icon::Volume : Icon::Silent));
    m_isUpdating = true;
    const auto isDone = wil::scope_exit([this] { m_isUpdating = false; });
    m_volume.Value(m_playback.Volume() * 100);
    m_trip.Value(std::round(m_picture.Chosen().trip * 100));
    if (const OpenedSong* song = m_playback.Song())
    {
        m_place.Maximum(song->seconds);
    }
    ShowTime();
    if (isPlaying)
    {
        m_timer.Start();
    }
    else
    {
        m_timer.Stop();
    }
}

void ControlBar::ShowRecording(bool isRecording)
{
    const Texts& texts = CurrentTexts();
    m_record.Content(slipway::CreateIcon(m_icons.Get(isRecording ? Icon::StopRecording : Icon::Record),
                                         L"ToolbarIconSize"));
    const wchar_t* const name = isRecording ? texts.stopRecording() : texts.recordVideo();
    Name(m_record, name, name);
}

void ControlBar::UpdateQueue()
{
    m_next.IsEnabled(m_playback.CanPlayNext());
    if (m_queuePanel)
    {
        m_queuePanel->Update();
    }
}

void ControlBar::ShowTime()
{
    const OpenedSong* song = m_playback.Song();
    if (!song)
    {
        return;
    }
    const double position = m_playback.Position();
    const bool wasUpdating = std::exchange(m_isUpdating, true);
    const auto isDone = wil::scope_exit([this, wasUpdating] { m_isUpdating = wasUpdating; });
    m_place.Value(position);
    const winrt::hstring time{std::format(L"{} / {}", ClockText(position), ClockText(song->seconds))};
    if (m_time.Text() != time)
    {
        m_time.Text(time);
    }
}

} // namespace mirrie
