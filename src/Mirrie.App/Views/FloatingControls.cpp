#include "pch.h"
#include "Views/FloatingControls.h"
#include "Slipway/Controls/Motion.h"

namespace mirrie
{

using namespace winrt::Microsoft::UI::Xaml;

namespace
{

constexpr const wchar_t* ErrorContext = L"Controls";
constexpr std::chrono::milliseconds TimeToHide{2500};
constexpr std::chrono::milliseconds FadeTime{250};

bool IsInside(winrt::Windows::Foundation::Point point, UIElement const& control, UIElement const& surface)
{
    const auto element = control.as<FrameworkElement>();
    const auto start = element.TransformToVisual(surface).TransformPoint({0, 0});
    return point.X >= start.X && point.X < start.X + element.ActualWidth() && point.Y >= start.Y &&
           point.Y < start.Y + element.ActualHeight();
}

} // namespace

FloatingControls::FloatingControls(Controls::Grid const& surface, std::vector<UIElement> controls,
                                   std::function<bool()> mayHide, slipway::ErrorReporter& errors)
    : m_surface{surface}, m_controls{std::move(controls)}, m_mayHide{std::move(mayHide)}, m_errors{errors}
{
    if (slipway::AnimationsEnabled())
    {
        for (const UIElement& control : m_controls)
        {
            ScalarTransition transition;
            transition.Duration(FadeTime);
            control.OpacityTransition(transition);
        }
    }
    m_timer = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread().CreateTimer();
    m_timer.Interval(TimeToHide);
    m_timer.IsRepeating(true);
    m_timer.Tick([this](auto&&, auto&&) { m_errors.Guard(ErrorContext, [&] { HideIfUnused(); }); });
    m_moved = winrt::box_value(
        Input::PointerEventHandler{[this](auto&&, Input::PointerRoutedEventArgs const& args) {
            m_errors.Guard(ErrorContext, [&] {
                // Windows also reports a move when only the window below the mouse has changed.
                const auto mouse = args.GetCurrentPoint(m_surface).Position();
                if (mouse != m_mouse)
                {
                    m_mouse = mouse;
                    Show();
                }
            });
        }});
    m_pressed =
        winrt::box_value(Input::KeyEventHandler{[this](auto&&, Input::KeyRoutedEventArgs const& args) {
            m_errors.Guard(ErrorContext, [&] {
                // Whoever changes the picture with a key wants to see the picture.
                if (args.Key() == winrt::Windows::System::VirtualKey::Tab)
                {
                    Show();
                }
            });
        }});
    m_left = m_surface.PointerExited(winrt::auto_revoke, [this](auto&&, auto&&) { m_mouse.reset(); });
    m_surface.AddHandler(UIElement::PointerMovedEvent(), m_moved, true);
    m_surface.AddHandler(UIElement::PreviewKeyDownEvent(), m_pressed, true);
    m_timer.Start();
}

FloatingControls::~FloatingControls()
{
    m_timer.Stop();
    m_surface.RemoveHandler(UIElement::PointerMovedEvent(), m_moved);
    m_surface.RemoveHandler(UIElement::PreviewKeyDownEvent(), m_pressed);
}

void FloatingControls::Show()
{
    Fade(true);
    m_timer.Start();
}

void FloatingControls::HideIfUnused()
{
    if (!m_mayHide())
    {
        Fade(true);
    }
    else if (!IsUsed())
    {
        Fade(false);
    }
}

bool FloatingControls::IsUsed() const
{
    const XamlRoot root = m_surface.XamlRoot();
    if (!root)
    {
        return true;
    }
    // A menu, a panel or a dialog.
    if (Media::VisualTreeHelper::GetOpenPopupsForXamlRoot(root).Size() > 0)
    {
        return true;
    }
    if (m_mouse && std::ranges::any_of(m_controls, [&](const UIElement& control) {
            return IsInside(*m_mouse, control, m_surface);
        }))
    {
        return true;
    }
    const auto focused = Input::FocusManager::GetFocusedElement(root).try_as<UIElement>();
    return focused && focused.FocusState() == FocusState::Keyboard;
}

void FloatingControls::Fade(bool isVisible)
{
    if (isVisible == m_isVisible)
    {
        return;
    }
    m_isVisible = isVisible;
    for (const UIElement& control : m_controls)
    {
        control.Opacity(isVisible ? 1 : 0);
        control.IsHitTestVisible(isVisible);
    }
    ShowPointer(isVisible);
}

void FloatingControls::ShowPointer(bool isVisible) const
{
    winrt::Microsoft::UI::Input::InputCursor cursor{nullptr};
    if (!isVisible)
    {
        cursor = winrt::Microsoft::UI::Input::InputSystemCursor::Create(
            winrt::Microsoft::UI::Input::InputSystemCursorShape::Arrow);
        // A closed cursor has no picture any more.
        cursor.Close();
    }
    m_surface.as<IUIElementProtected>().ProtectedCursor(cursor);
}

} // namespace mirrie
