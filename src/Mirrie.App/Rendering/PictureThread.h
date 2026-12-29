#pragma once

#include <dxgi1_3.h>

#include "Analysis/MusicFollower.h"
#include "ImageSet.h"
#include "LiveRecording.h"
#include "Player.h"
#include "Slipway.Core/Domain/Picture.h"
#include "Playback/Afterglow.h"
#include "Playback/PictureClock.h"
#include "Playback/StepTimer.h"
#include "QualityControl.h"
#include "Styles/Director.h"
#include "Styles/Effects.h"
#include "VisualRenderer.h"
#include "WorkTimer.h"

namespace mirrie
{

struct PictureOptions
{
    Variation variation;
    Direction direction;
    Effects effects;
    Quality quality{Quality::Automatic};
    bool isGuarded{};
    // In seconds.
    double soundDelay{};
    // Instead of the ones of the style.
    std::optional<SongColors> colors;
    // To appear in the picture. Null if there is none.
    std::shared_ptr<const slipway::Picture> cover;
    // For styles that take images apart. Null if there are none.
    std::shared_ptr<const ImageSet> images;
};

// Where the picture is shown.
struct PictureArea
{
    // In pixels of the screen. Nothing is drawn without one.
    PictureSize size;
    // How many of them belong to one unit of the window.
    float scaleX{1};
    float scaleY{1};

    bool operator==(const PictureArea&) const = default;
};

// Draws the music that is audible, on a thread of its own, so that the window never has to wait for the
// graphics card, nor the picture for the window. Everything public belongs to the UI thread.
class PictureThread
{
public:
    // All of them are called by the drawing thread.
    struct Events
    {
        // There is something to show, and what was there before is gone.
        std::function<void(wil::com_ptr<IDXGISwapChain1>)> created;
        std::function<void(std::wstring)> log;
        // Belongs into a catch block. No more pictures follow.
        std::function<void()> failed;
        // The video is complete.
        std::function<void(std::shared_ptr<const Recording>)> recorded;
        // Belongs into a catch block. Nothing can play the file.
        std::function<void(std::filesystem::path file)> notRecorded;
    };

    PictureThread(const Player& player, Events events);
    ~PictureThread();
    PictureThread(const PictureThread&) = delete;
    PictureThread& operator=(const PictureThread&) = delete;

    void SetArea(const PictureArea& area);
    void SetOptions(const PictureOptions& options);
    // Nothing is drawn while nobody can see it.
    void SetVisible(bool isVisible);
    // Turns what is shown from now on into this video, until the next call. Without a file, the recording
    // ends.
    void Record(std::filesystem::path file);
    // After the music has started or changed.
    void Wake();
    // The director may have changed it by itself.
    [[nodiscard]] Variation Shown() const;

private:
    struct Order
    {
        PictureArea area;
        PictureOptions options;
        // Empty if nothing is recorded.
        std::filesystem::path video;
        bool isVisible{};
    };

    // Everything that is lost together with the graphics card.
    struct Stage
    {
        explicit Stage(PictureSize size);

        void Resize(const PictureArea& area);

        GraphicsDevice graphics;
        wil::com_ptr<IDXGISwapChain2> pictures;
        wil::unique_handle isReady;
        wil::com_ptr<ID3D11RenderTargetView> target;
        VisualRenderer renderer;
        WorkTimer timer;
        PictureArea area;
        PictureSize innerSize;
    };

    // How much was drawn since the last break.
    struct Work
    {
        double start{};
        double busy{};
        int pictures{};
    };

    void Change(const std::function<void(Order&)>& change);
    void Run();
    // Whether the picture is dark or cannot be seen.
    [[nodiscard]] bool MayRest(const Order& order) const;
    void Rest();
    void Draw(const Order& order);
    void DrawNext(const Order& order, double now);
    void Direct(const PictureOptions& options);
    // Starts or ends a recording as it was ordered. The next steps belong to it.
    void FollowVideo(const Order& order);
    void StopVideo();
    void Keep(const MusicFeatures& music, int64_t step, double place, bool isGuarded);
    // Starts again if the graphics card was lost. Belongs into a catch block.
    void Recover();
    void KeepScreenOn(bool isMoving);

    const Player& m_player;
    Events m_events;
    mutable std::mutex m_lock;
    Order m_order;
    std::atomic<bool> m_isEnding{};
    std::atomic<bool> m_hasNews{true};
    Variation m_shown;
    wil::unique_event m_wake{wil::EventOptions::None};

    // Only the drawing thread.
    std::optional<Stage> m_stage;
    std::optional<Director> m_director;
    // Of the last step.
    StageValues m_values;
    MusicFollower m_music;
    Afterglow m_afterglow;
    StepTimer m_steps;
    PictureClock m_clock;
    QualityControl m_quality;
    Work m_work;
    int64_t m_song{};
    // Stays for a moment when the player has already moved on, because it is still audible.
    std::shared_ptr<const OpenedSong> m_audibleSong;
    // The one that the renderer has.
    std::shared_ptr<const slipway::Picture> m_cover;
    std::shared_ptr<const ImageSet> m_images;
    // The one that was ordered last, even if it has failed.
    std::filesystem::path m_video;
    std::optional<LiveRecording> m_recording;
    double m_lastTime{};
    double m_lastLoss{};
    int m_losses{};
    bool m_keepsScreenOn{};

    std::thread m_thread;
};

} // namespace mirrie
