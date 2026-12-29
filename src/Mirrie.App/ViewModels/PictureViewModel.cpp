#include "pch.h"
#include "ViewModels/PictureViewModel.h"

#include <random>

#include "Language/Texts.h"
#include "Slipway/Composition/BackgroundWork.h"

namespace mirrie
{

PictureViewModel::PictureViewModel(UserSettings& settings, const slipway::ThemeService& themes,
                                   slipway::ErrorReporter& errors)
    : m_settings{settings}, m_themes{themes}, m_errors{errors},
      m_file{slipway::SettingsFilePath(Identity).replace_filename(L"variations.json"), Identity}
{
    Disconnect();
    const PictureSettings& chosen = Chosen();
    m_wanted = {.style = chosen.style, .mixing = chosen.mixing, .companion = chosen.companion};
    const slipway::Result<SavedVariations> saved = m_file.Load();
    m_maySave = saved.HasValue();
    if (m_maySave)
    {
        m_saved = saved.Value();
    }
    else
    {
        m_errors.Report(L"Remembered variations", saved.Error().Message());
    }
}

PictureViewModel::~PictureViewModel()
{
    m_loading.request_stop();
}

void PictureViewModel::Connect(std::function<void()> changed, std::function<Variation()> shown)
{
    m_changed = std::move(changed);
    m_shown = std::move(shown);
}

void PictureViewModel::Disconnect()
{
    m_changed = [] {};
    m_shown = [this] { return m_wanted; };
}

PictureOptions PictureViewModel::Options() const
{
    const PictureSettings& chosen = Chosen();
    PictureOptions options{.variation = m_wanted,
                           .direction = chosen.direction,
                           .effects = chosen.effects,
                           .quality = chosen.quality,
                           .isGuarded = chosen.isGuarded,
                           .soundDelay = chosen.soundDelay / 1000};
    options.variation.trip = chosen.trip;
    if (m_info && m_info->cover && chosen.showsCover)
    {
        // Belongs to the info.
        options.cover = {m_info, &*m_info->cover};
    }
    options.images = m_images;
    if (chosen.colors == PictureColors::Cover && m_info)
    {
        options.colors = m_info->colors;
    }
    if (chosen.colors == PictureColors::Program)
    {
        // The pictures are dark in either mode.
        const slipway::ColorValue& accent = m_themes.Style().dark.accent;
        options.colors = ColorsAround(accent.red, accent.green, accent.blue);
    }
    return options;
}

const PictureSettings& PictureViewModel::Chosen() const noexcept
{
    return m_settings.Current().picture;
}

void PictureViewModel::Change(const std::function<void(PictureSettings&)>& change)
{
    m_settings.Change([&](Settings& settings) { change(settings.picture); });
    m_changed();
}

void PictureViewModel::Demand(const Variation& variation)
{
    const uint32_t request = m_wanted.request + 1;
    m_wanted = variation;
    m_wanted.request = request;
    m_changed();
}

void PictureViewModel::StartSong(const std::wstring& name)
{
    const bool isFirst = m_song.empty();
    const Variation shown = Shown();
    m_song = name;
    m_info = nullptr;
    LoadImages();
    if (const Variation* const own = SavedVariations::Find(m_saved.ofSongs, name))
    {
        Show(*own);
        return;
    }
    const PictureSettings& chosen = Chosen();
    // Where styles come and go, a new song is no reason to go back to the first one.
    Demand({.style = chosen.direction.changesStyle && !isFirst ? shown.style : chosen.style,
            .seed = SeedFor(name),
            .mixing = chosen.mixing,
            .companion = chosen.companion});
}

void PictureViewModel::UseInfo(std::shared_ptr<const TrackInfo> info)
{
    m_info = std::move(info);
    if (Chosen().imageFolder.empty())
    {
        LoadImages();
    }
    m_changed();
}

void PictureViewModel::ChooseImageFolder(const std::wstring& folder)
{
    Change([&folder](PictureSettings& chosen) { chosen.imageFolder = folder; });
    LoadImages();
}

void PictureViewModel::LoadImages()
{
    m_loading.request_stop();
    m_loading = {};
    const std::wstring& folder = Chosen().imageFolder;
    if (folder.empty())
    {
        m_images = nullptr;
        if (m_info && m_info->cover)
        {
            const slipway::Picture& cover = *m_info->cover;
            m_images = std::make_shared<const ImageSet>(
                PictureSize{static_cast<UINT>(cover.size.width), static_cast<UINT>(cover.size.height)},
                cover.pixels);
        }
        m_changed();
        return;
    }
    slipway::RunInBackground(
        m_errors, L"Images", m_loading.get_token(),
        [folder, seed = SeedFor(m_song)] { return mirrie::LoadImages(folder, seed); },
        [this](const slipway::Result<ImageSet>& loaded) {
            if (!loaded.HasValue())
            {
                m_errors.Report(L"Images", loaded.Error().Message());
                return;
            }
            const bool hasImages = !loaded.Value().pixels.empty();
            m_images = hasImages ? std::make_shared<const ImageSet>(loaded.Value()) : nullptr;
            m_changed();
            if (!hasImages)
            {
                m_errors.Report(L"Images", CurrentTexts().noImages());
            }
        });
}

void PictureViewModel::ChooseStyle(StyleId style)
{
    m_settings.Change([style](Settings& settings) { settings.picture.style = style; });
    Variation variation = m_wanted;
    variation.style = style;
    Demand(variation);
}

void PictureViewModel::ChooseMixing(Mixing mixing, StyleId companion)
{
    m_settings.Change([mixing, companion](Settings& settings) {
        settings.picture.mixing = mixing;
        settings.picture.companion = companion;
    });
    Variation variation = Shown();
    variation.mixing = mixing;
    variation.companion = companion;
    Demand(variation);
}

void PictureViewModel::RollVariation()
{
    const PictureSettings& chosen = Chosen();
    Demand({.style = Shown().style,
            .seed = std::random_device{}(),
            .mixing = chosen.mixing,
            .companion = chosen.companion});
}

void PictureViewModel::ShowNextStyle()
{
    const std::span<const Style> styles = AllStyles();
    const auto present = std::ranges::find(styles, Shown().style, &Style::id);
    ChooseStyle(styles[(static_cast<size_t>(present - styles.begin()) + 1) % styles.size()].id);
}

void PictureViewModel::ChangeTrip(float difference)
{
    Change([difference](PictureSettings& picture) {
        picture.trip = std::clamp(picture.trip + difference, Variation::CalmestTrip, Variation::WildestTrip);
    });
}

Variation PictureViewModel::Shown() const
{
    Variation shown = m_shown();
    shown.trip = Chosen().trip;
    return shown;
}

const SavedVariations& PictureViewModel::Saved() const noexcept
{
    return m_saved;
}

void PictureViewModel::Remember()
{
    const Variation shown = Shown();
    SavedVariations::Put(m_saved.remembered, {NameOf(shown), shown});
    Save();
}

void PictureViewModel::Forget(const std::wstring& name)
{
    SavedVariations::Remove(m_saved.remembered, name);
    Save();
}

void PictureViewModel::Show(const Variation& variation)
{
    m_settings.Change([trip = variation.trip](Settings& settings) { settings.picture.trip = trip; });
    Demand(variation);
}

bool PictureViewModel::IsForSong() const
{
    return SavedVariations::Find(m_saved.ofSongs, m_song) != nullptr;
}

void PictureViewModel::UseForSong(bool isForSong)
{
    if (isForSong)
    {
        SavedVariations::Put(m_saved.ofSongs, {m_song, Shown()});
    }
    else
    {
        SavedVariations::Remove(m_saved.ofSongs, m_song);
    }
    Save();
}

void PictureViewModel::Save()
{
    if (!m_maySave)
    {
        m_errors.Report(L"Remembered variations", L"The damaged file is left as it is. Nothing was saved.");
        return;
    }
    if (const std::optional<slipway::FileError> error = m_file.Save(m_saved))
    {
        m_errors.Report(L"Remembered variations", error->Message());
    }
}

} // namespace mirrie
