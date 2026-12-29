#pragma once

#include "Composition/UserSettings.h"
#include "Rendering/PictureThread.h"
#include "Slipway/Themes/ThemeService.h"
#include "Styles/SavedVariations.h"
#include "TrackInfo.h"

namespace mirrie
{

// How the picture looks: what the user has chosen, the variation of the present song, and its colors and
// cover.
class PictureViewModel
{
public:
    PictureViewModel(UserSettings& settings, const slipway::ThemeService& themes,
                     slipway::ErrorReporter& errors);
    ~PictureViewModel();
    PictureViewModel(const PictureViewModel&) = delete;
    PictureViewModel& operator=(const PictureViewModel&) = delete;

    // changed runs after every change, also one of the settings. shown tells what is visible at the moment.
    void Connect(std::function<void()> changed, std::function<Variation()> shown);
    void Disconnect();

    [[nodiscard]] PictureOptions Options() const;
    [[nodiscard]] const PictureSettings& Chosen() const noexcept;
    // For everything that keeps the present variation.
    void Change(const std::function<void(PictureSettings&)>& change);

    // The same song starts with the same variation each time, and with the one that the user has chosen for
    // it.
    void StartSong(const std::wstring& name);
    // Null: nothing is known about the song.
    void UseInfo(std::shared_ptr<const TrackInfo> info);

    // Images for styles that take some apart. Without a folder, they get the cover.
    void ChooseImageFolder(const std::wstring& folder);

    void ChooseStyle(StyleId style);
    void ChooseMixing(Mixing mixing, StyleId companion);
    void RollVariation();
    void ShowNextStyle();
    void ChangeTrip(float difference);

    [[nodiscard]] Variation Shown() const;
    [[nodiscard]] const SavedVariations& Saved() const noexcept;
    // The visible one.
    void Remember();
    void Forget(const std::wstring& name);
    void Show(const Variation& variation);
    [[nodiscard]] bool IsForSong() const;
    void UseForSong(bool isForSong);

private:
    void LoadImages();
    void Demand(const Variation& variation);
    void Save();

    UserSettings& m_settings;
    const slipway::ThemeService& m_themes;
    slipway::ErrorReporter& m_errors;
    VariationsFile m_file;
    SavedVariations m_saved;
    // Otherwise there is something in the file that would be lost.
    bool m_maySave{};
    std::function<void()> m_changed;
    std::function<Variation()> m_shown;
    // What was asked for last. The director may have moved on.
    Variation m_wanted;
    std::wstring m_song;
    std::shared_ptr<const TrackInfo> m_info;
    std::shared_ptr<const ImageSet> m_images;
    // Another song or folder makes the images superfluous that are still on their way.
    std::stop_source m_loading;
};

} // namespace mirrie
