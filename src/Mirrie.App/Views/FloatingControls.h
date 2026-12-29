#pragma once

#include "Slipway/Composition/ErrorReporter.h"

namespace mirrie
{

// Lets everything that lies on the picture disappear while nobody uses it, together with the mouse pointer.
class FloatingControls
{
public:
    // mayHide says whether there is a picture to look at.
    FloatingControls(winrt::Microsoft::UI::Xaml::Controls::Grid const& surface,
                     std::vector<winrt::Microsoft::UI::Xaml::UIElement> controls,
                     std::function<bool()> mayHide, slipway::ErrorReporter& errors);
    ~FloatingControls();
    FloatingControls(const FloatingControls&) = delete;
    FloatingControls& operator=(const FloatingControls&) = delete;

    // They stay for a moment.
    void Show();

private:
    void HideIfUnused();
    void Fade(bool isVisible);
    void ShowPointer(bool isVisible) const;
    [[nodiscard]] bool IsUsed() const;

    winrt::Microsoft::UI::Xaml::Controls::Grid m_surface;
    std::vector<winrt::Microsoft::UI::Xaml::UIElement> m_controls;
    std::function<bool()> m_mayHide;
    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer m_timer{nullptr};
    // On the surface, so that the controls below the mouse do not take them away.
    winrt::Windows::Foundation::IInspectable m_moved;
    winrt::Windows::Foundation::IInspectable m_pressed;
    winrt::Microsoft::UI::Xaml::UIElement::PointerExited_revoker m_left;
    // Empty while it is outside of the window.
    std::optional<winrt::Windows::Foundation::Point> m_mouse;
    bool m_isVisible{true};
};

} // namespace mirrie
