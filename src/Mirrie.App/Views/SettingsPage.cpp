#include "pch.h"
#include "Views/SettingsPage.h"

#include "Language/Texts.h"
#include "Slipway.Core/Language/Language.h"
#include "Slipway.Core/Platform/WindowsShell.h"
#include "Slipway/Controls/SettingsCard.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Controls/SwitchButton.h"
#include "Slipway/Controls/ValueSlider.h"
#include "Slipway/Settings/CommonCards.h"
#include "Slipway/Settings/ShortcutsCard.h"
#include "Slipway/Settings/Slipway.AppearanceView.xaml.h"
#include "Themes/Icons.h"
#include "Views/PicturePanels.h"

namespace mirrie
{

SettingsPage::SettingsPage(Services& services, const slipway::WindowCommands& commands, Actions actions)
    : m_services{services}, m_commands{commands}, m_actions{std::move(actions)},
      m_page{winrt::make_self<TopicsPage>(slipway::CurrentTexts().settings(), services.scrolling,
                                          services.icons, services.errors, m_actions.close)}
{
    const slipway::Texts& texts = slipway::CurrentTexts();
    m_page->AddTopic(CurrentTexts().picture(), Icon::Style, [this] { ShowPicture(); });
    m_page->AddTopic(CurrentTexts().playback(), Icon::Volume, [this] { ShowPlayback(); });
    m_page->AddTopic(texts.appearance(), Icon::Look, [this] { ShowAppearance(); });
    m_page->AddTopic(texts.mouseAndKeyboard(), Icon::Mouse, [this] { ShowKeys(); });
    m_language = m_page->AddTopic(texts.language(), Icon::Language, [this] {
        slipway::AddLanguageCard(*m_page, m_services.sections, m_services.settings, m_services.icons,
                                 m_services.errors, m_actions.changeLanguage);
    });
    m_page->AddTopic(texts.about(Identity.name).c_str(), Icon::Update, [this] { ShowAbout(); });
    m_page->OpenLast(m_services.settingsPlace);
    m_updatesChanged = m_services.updates.Changed(
        [this] { m_services.errors.Guard(L"Updates", [&] { m_page->Update(); }); });
}

SettingsPage::~SettingsPage()
{
    m_services.updates.Changed(m_updatesChanged);
}

winrt::Microsoft::UI::Xaml::FrameworkElement SettingsPage::Element() const
{
    return *m_page;
}

void SettingsPage::OpenLanguage()
{
    m_page->Open(m_language);
}

void SettingsPage::ShowPicture()
{
    const Texts& texts = CurrentTexts();
    PictureViewModel& picture = m_services.picture;
    const auto card =
        slipway::AddCard(m_page->Page(), m_services.sections, texts.picture(), L"settings.picture");
    AddStyleChoices(card, picture, m_services.errors);
    const slipway::ValueSlider trip{
        {.name = L"Trip",
         .unit = L"%",
         .factor = 100,
         .minimum = Variation::CalmestTrip,
         .maximum = Variation::WildestTrip,
         .step = 1,
         .read = [&picture] { return picture.Chosen().trip; },
         .write =
             [&picture](double value) {
                 picture.Change(
                     [value](PictureSettings& chosen) { chosen.trip = static_cast<float>(value); });
             },
         .reset =
             [&picture] {
                 picture.Change([](PictureSettings& chosen) { chosen.trip = PictureSettings::StandardTrip; });
             }},
        m_services.errors};
    card.Children().Append(trip.Element());
    slipway::AddHint(card, texts.tripHint());

    const auto quality = [&picture](const wchar_t* name, Quality value) {
        return slipway::SettingChoice{name, picture.Chosen().quality == value, [&picture, value] {
                                          picture.Change(
                                              [value](PictureSettings& chosen) { chosen.quality = value; });
                                      }};
    };
    slipway::AddChoices(card, texts.quality(),
                        {quality(texts.automatic(), Quality::Automatic),
                         quality(texts.saving(), Quality::Saving), quality(texts.high(), Quality::High)},
                        m_services.errors);
    slipway::AddHint(card, texts.qualityHint());
    AddChangesCard();
    AddColorsCard();
    AddImagesCard();
    AddEffectsCard();
    AddVideoCard();
    AddFlashCard();
}

void SettingsPage::AddChangesCard()
{
    const Texts& texts = CurrentTexts();
    PictureViewModel& picture = m_services.picture;
    const Direction& direction = picture.Chosen().direction;
    const auto card =
        slipway::AddCard(m_page->Page(), m_services.sections, texts.changesStyle(), L"settings.changes");
    card.Children().Append(slipway::CreateSwitchButton(
        texts.changesStyle(), direction.changesStyle, m_services.errors, [&picture](bool isOn) {
            picture.Change([isOn](PictureSettings& chosen) { chosen.direction.changesStyle = isOn; });
        }));
    slipway::AddHint(card, texts.changesStyleHint());
    const auto pace = [&](const wchar_t* name, ChangePace value) {
        return slipway::SettingChoice{
            name, direction.pace == value, [&picture, value] {
                picture.Change([value](PictureSettings& chosen) { chosen.direction.pace = value; });
            }};
    };
    slipway::AddChoices(card, texts.pace(),
                        {pace(texts.rarely(), ChangePace::Rare), pace(texts.normally(), ChangePace::Normal),
                         pace(texts.often(), ChangePace::Often)},
                        m_services.errors);
    const auto order = [&](const wchar_t* name, bool isShuffled) {
        return slipway::SettingChoice{name, direction.isShuffled == isShuffled, [&picture, isShuffled] {
                                          picture.Change([isShuffled](PictureSettings& chosen) {
                                              chosen.direction.isShuffled = isShuffled;
                                          });
                                      }};
    };
    slipway::AddChoices(card, texts.order(), {order(texts.byChance(), true), order(texts.inTurn(), false)},
                        m_services.errors);
}

void SettingsPage::AddColorsCard()
{
    const Texts& texts = CurrentTexts();
    PictureViewModel& picture = m_services.picture;
    const auto card =
        slipway::AddCard(m_page->Page(), m_services.sections, texts.colors(), L"settings.colors");
    const auto source = [&picture](const wchar_t* name, PictureColors value) {
        return slipway::SettingChoice{name, picture.Chosen().colors == value, [&picture, value] {
                                          picture.Change(
                                              [value](PictureSettings& chosen) { chosen.colors = value; });
                                      }};
    };
    slipway::AddChoices(card, texts.colors(),
                        {source(texts.fromStyle(), PictureColors::Automatic),
                         source(texts.fromCover(), PictureColors::Cover),
                         source(texts.fromProgram(), PictureColors::Program)},
                        m_services.errors);
    slipway::AddHint(card, texts.colorsHint());
    card.Children().Append(slipway::CreateSwitchButton(
        texts.showCover(), picture.Chosen().showsCover, m_services.errors, [&picture](bool isOn) {
            picture.Change([isOn](PictureSettings& chosen) { chosen.showsCover = isOn; });
        }));
    slipway::AddHint(card, texts.showCoverHint());
}

void SettingsPage::AddImagesCard()
{
    const Texts& texts = CurrentTexts();
    PictureViewModel& picture = m_services.picture;
    const std::wstring& folder = picture.Chosen().imageFolder;
    const auto card =
        slipway::AddCard(m_page->Page(), m_services.sections, texts.images(), L"settings.images");
    slipway::AddChoices(card, texts.images(),
                        {{texts.fromCover(), folder.empty(),
                          [this, &picture] {
                              picture.ChooseImageFolder({});
                              m_page->Update();
                          }},
                         {texts.ownFolder(), !folder.empty(),
                          [this] {
                              m_services.chooser.ChooseFolder(
                                  [&picture = m_services.picture, page = m_page](const auto& path) {
                                      picture.ChooseImageFolder(path);
                                      page->Update();
                                  });
                          }}},
                        m_services.errors);
    if (!folder.empty())
    {
        slipway::AddHint(card, folder.c_str());
    }
    slipway::AddHint(card, texts.imagesHint());
}

void SettingsPage::AddVideoCard()
{
    const Texts& texts = CurrentTexts();
    const auto card = slipway::AddCard(m_page->Page(), m_services.sections, texts.video(), L"settings.video");
    card.Children().Append(
        slipway::CreateSwitchButton(texts.renderAgain(), m_services.settings.Current().rendersAgain,
                                    m_services.errors, [&settings = m_services.settings](bool isOn) {
                                        settings.Change([isOn](Settings& all) { all.rendersAgain = isOn; });
                                    }));
    slipway::AddHint(card, texts.renderAgainHint());
}

void SettingsPage::AddEffectsCard()
{
    const Texts& texts = CurrentTexts();
    const auto card =
        slipway::AddCard(m_page->Page(), m_services.sections, texts.effects(), L"settings.effects");
    const auto add = [&](const wchar_t* name, float Effects::* effect) {
        PictureViewModel& picture = m_services.picture;
        const slipway::ValueSlider slider{
            {.name = name,
             .unit = L"%",
             .factor = 100,
             .minimum = 0,
             .maximum = Effects::Most,
             .step = 5,
             .read = [&picture, effect] { return picture.Chosen().effects.*effect; },
             .write =
                 [&picture, effect](double value) {
                     picture.Change([&](PictureSettings& chosen) {
                         chosen.effects.*effect = static_cast<float>(value);
                     });
                 },
             .reset =
                 [&picture, effect] {
                     picture.Change(
                         [&](PictureSettings& chosen) { chosen.effects.*effect = Effects{}.*effect; });
                 }},
            m_services.errors};
        card.Children().Append(slider.Element());
    };
    add(texts.glow(), &Effects::glow);
    add(texts.rays(), &Effects::rays);
    add(texts.particles(), &Effects::particles);
    slipway::AddHint(card, texts.effectsHint());
}

void SettingsPage::AddFlashCard()
{
    const Texts& texts = CurrentTexts();
    const auto card =
        slipway::AddCard(m_page->Page(), m_services.sections, texts.flashGuard(), L"settings.flashGuard");
    card.Children().Append(slipway::CreateSwitchButton(
        texts.flashGuard(), m_services.picture.Chosen().isGuarded, m_services.errors, [this](bool isOn) {
            if (isOn)
            {
                m_services.picture.Change([](PictureSettings& chosen) { chosen.isGuarded = true; });
            }
            else
            {
                AskToTurnOffGuard();
            }
        }));
    slipway::AddHint(card, texts.flashGuardHint());
}

void SettingsPage::AskToTurnOffGuard()
{
    const Texts& texts = CurrentTexts();
    const auto dialog = slipway::BuildDialog(*m_page, texts.turnOffTitle(),
                                             slipway::CreateText(texts.turnOffWarning(), L"FormTextStyle"));
    dialog.PrimaryButtonText(texts.turnOff());
    dialog.CloseButtonText(texts.keepOn());
    slipway::StartAtCloseButton(dialog);
    m_services.dialogs.Show(
        dialog, [this, page = m_page](winrt::Microsoft::UI::Xaml::Controls::ContentDialogResult chosen) {
            using winrt::Microsoft::UI::Xaml::Controls::ContentDialogResult;
            if (chosen == ContentDialogResult::Primary)
            {
                m_services.picture.Change([](PictureSettings& settings) { settings.isGuarded = false; });
            }
            // The switch shows what is true.
            page->Update();
        });
}

void SettingsPage::ShowPlayback()
{
    const Texts& texts = CurrentTexts();
    PictureViewModel& picture = m_services.picture;
    const auto card =
        slipway::AddCard(m_page->Page(), m_services.sections, texts.playback(), L"settings.playback");
    const slipway::ValueSlider delay{
        {.name = texts.soundDelay(),
         .unit = L"ms",
         .factor = 1,
         .minimum = PictureSettings::LeastDelay,
         .maximum = PictureSettings::MostDelay,
         .step = 5,
         .read = [&picture] { return picture.Chosen().soundDelay; },
         .write =
             [&picture](double value) {
                 picture.Change([value](PictureSettings& chosen) { chosen.soundDelay = value; });
             },
         .reset = [&picture] { picture.Change([](PictureSettings& chosen) { chosen.soundDelay = 0; }); }},
        m_services.errors};
    card.Children().Append(delay.Element());
    slipway::AddHint(card, texts.soundDelayHint());
}

void SettingsPage::ShowAppearance()
{
    m_page->Page().Children().Append(winrt::make<winrt::Slipway::implementation::AppearanceView>(
        m_services.themes, m_services.background, m_services.chooser,
        [] { slipway::OpenWithWindows(L"ms-settings:colors"); }, m_services.sections, m_services.icons,
        m_services.errors));
}

void SettingsPage::ShowKeys()
{
    slipway::AddScrollingCard(*m_page, m_services.sections, m_services.scrolling, m_services.errors);
    slipway::AddShortcutsCard(
        *m_page, m_services.sections, [this] { return m_commands.All(); }, {}, m_services.shortcuts,
        m_services.icons, m_services.errors);
}

void SettingsPage::ShowAbout()
{
    slipway::AddAboutCard(
        *m_page, m_services.sections,
        {.program = Identity,
         .version = Version,
         .author = L"xcruell",
         .logo = Icon::Mirrie,
         .credits = CurrentTexts().credits(),
         .openLicenses =
             [] { slipway::OpenWithWindows((slipway::ProgramDirectory() / L"licenses").wstring()); }},
        m_services.icons, m_services.errors);
    slipway::AddFileTypesCard(*m_page, m_services.sections, Identity, OfferedFiles(), m_services.errors);
    slipway::AddOtherProgramsCard(*m_page, m_services.sections, Identity, m_services.errors);
    slipway::AddUpdateCard(*m_page, m_services.sections, m_services.updates, m_services.dialogs,
                           m_services.scrolling, m_services.errors, m_actions.closeWindow);
}

} // namespace mirrie
