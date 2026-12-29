#pragma once

#include "Slipway/Themes/IconProvider.h"
#include "ViewModels/PictureViewModel.h"

namespace mirrie
{

// Which style is shown, and which one works on it.
void AddStyleChoices(winrt::Microsoft::UI::Xaml::Controls::Panel const& card, PictureViewModel& picture,
                     slipway::ErrorReporter& errors);

// Remembers the visible variation, alone or for the song, and brings back earlier ones.
[[nodiscard]] winrt::Microsoft::UI::Xaml::UIElement CreateVariationsPanel(PictureViewModel& picture,
                                                                          slipway::IconProvider& icons,
                                                                          slipway::ErrorReporter& errors);

} // namespace mirrie
