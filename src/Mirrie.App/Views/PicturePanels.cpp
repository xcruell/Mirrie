#include "pch.h"
#include "Views/PicturePanels.h"

#include "Language/Texts.h"
#include "Slipway/Controls/SettingsCard.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Controls/SwitchButton.h"
#include "Slipway/Themes/ThemeResource.h"
#include "Themes/Icons.h"

namespace mirrie
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

namespace
{

constexpr const wchar_t* ErrorContext = L"Variations";

using FillList = std::function<void()>;

Grid CreateRow(const SavedVariation& saved, PictureViewModel& picture, slipway::IconProvider& icons,
               slipway::ErrorReporter& errors, const std::shared_ptr<FillList>& fill)
{
    Button show;
    show.Style(slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"VariationButtonStyle"));
    show.Content(winrt::box_value(winrt::hstring{saved.name}));
    show.Click([&picture, &errors, variation = saved.variation](auto&&, auto&&) {
        errors.Guard(ErrorContext, [&] { picture.Show(variation); });
    });
    Button forget;
    forget.Style(slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"ToolbarButtonStyle"));
    forget.Content(slipway::CreateIcon(icons.Get(Icon::Remove), L"QueueIconSize"));
    const winrt::hstring name = CurrentTexts().forgetVariation();
    Automation::AutomationProperties::SetName(forget, std::format(L"{}: {}", name, saved.name));
    ToolTipService::SetToolTip(forget, winrt::box_value(name));
    forget.Click([&picture, &errors, saved = saved.name, weakFill = std::weak_ptr{fill}](auto&&, auto&&) {
        errors.Guard(ErrorContext, [&] {
            picture.Forget(saved);
            if (const auto again = weakFill.lock())
            {
                (*again)();
            }
        });
    });
    Grid row;
    row.ColumnDefinitions().Append(ColumnDefinition{});
    ColumnDefinition last;
    last.Width(GridLengthHelper::Auto());
    row.ColumnDefinitions().Append(last);
    Grid::SetColumn(forget, 1);
    row.Children().Append(show);
    row.Children().Append(forget);
    return row;
}

} // namespace

void AddStyleChoices(Panel const& card, PictureViewModel& picture, slipway::ErrorReporter& errors)
{
    const Texts& texts = CurrentTexts();
    const PictureSettings& chosen = picture.Chosen();
    const StyleId shown = picture.Shown().style;
    std::vector<slipway::SettingChoice> styles;
    std::vector<slipway::SettingChoice> companions{
        {texts.automatic(), chosen.mixing == Mixing::ByChance,
         [&picture] { picture.ChooseMixing(Mixing::ByChance, picture.Chosen().companion); }},
        {texts.unmixed(), chosen.mixing == Mixing::Never,
         [&picture] { picture.ChooseMixing(Mixing::Never, picture.Chosen().companion); }}};
    for (const mirrie::Style& style : AllStyles())
    {
        styles.push_back(
            {style.name, style.id == shown, [&picture, id = style.id] { picture.ChooseStyle(id); }});
        companions.push_back({style.name, chosen.mixing == Mixing::Chosen && style.id == chosen.companion,
                              [&picture, id = style.id] { picture.ChooseMixing(Mixing::Chosen, id); }});
    }
    slipway::AddChoices(card, texts.style(), std::move(styles), errors);
    slipway::AddChoices(card, texts.mixedWith(), std::move(companions), errors);
}

UIElement CreateVariationsPanel(PictureViewModel& picture, slipway::IconProvider& icons,
                                slipway::ErrorReporter& errors)
{
    const Texts& texts = CurrentTexts();
    StackPanel panel;
    panel.Width(slipway::ThemeResource<double>(L"VariationsWidth"));
    StackPanel list;
    // The panel keeps it alive, and with it everything that the buttons need.
    const auto fill = std::make_shared<FillList>();
    *fill = [weakList = winrt::make_weak(list), weakFill = std::weak_ptr{fill}, &picture, &icons, &errors] {
        const auto rows = weakList.get();
        const auto again = weakFill.lock();
        if (!rows || !again)
        {
            return;
        }
        rows.Children().Clear();
        const std::vector<SavedVariation>& remembered = picture.Saved().remembered;
        // The latest one first.
        for (auto saved = remembered.rbegin(); saved != remembered.rend(); ++saved)
        {
            rows.Children().Append(CreateRow(*saved, picture, icons, errors, again));
        }
    };
    slipway::AddButton(panel, texts.rememberVariation(), errors, [&picture, fill] {
        picture.Remember();
        (*fill)();
    });
    panel.Children().Append(slipway::CreateSwitchButton(texts.alwaysForSong(), picture.IsForSong(), errors,
                                                        [&picture](bool isOn) { picture.UseForSong(isOn); }));
    const auto heading = slipway::CreateText(texts.variations(), L"SettingNameStyle");
    heading.Margin(slipway::ThemeResource<Thickness>(L"SettingRowMargin"));
    panel.Children().Append(heading);
    ScrollViewer scroller;
    scroller.MaxHeight(slipway::ThemeResource<double>(L"VariationsHeight"));
    scroller.Content(list);
    panel.Children().Append(scroller);
    (*fill)();
    return panel;
}

} // namespace mirrie
