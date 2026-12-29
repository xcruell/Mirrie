#include <Windows.h>
#include <CppUnitTest.h>

#include <algorithm>
#include <format>
#include <fstream>
#include <set>

#include "Playback/PlayQueue.h"
#include "Playback/PlaylistFile.h"
#include "Playback/SongFiles.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace mirrie::tests
{

namespace
{

PlayQueue QueueOf(int count)
{
    std::vector<std::filesystem::path> files;
    for (int number = 1; number <= count; ++number)
    {
        files.emplace_back(L"C:\\Music\\" + std::to_wstring(number) + L".mp3");
    }
    PlayQueue queue;
    queue.Replace(files);
    return queue;
}

// The ids as they play until the queue ends, at most this many.
std::vector<int64_t> PlayAll(PlayQueue& queue, size_t most = 100)
{
    std::vector<int64_t> played;
    std::optional<int64_t> next = queue.Present() ? queue.Following() : queue.First();
    for (; next && played.size() < most; next = queue.Following())
    {
        queue.Select(*next);
        played.push_back(*next);
    }
    return played;
}

// Below %TEMP%\MirrieTest. Always starts empty, and is gone at the end. Has a name of its own in every
// process, because tests can run side by side.
class SongFolder
{
public:
    SongFolder()
        : path{std::filesystem::temp_directory_path() / L"MirrieTest" /
               std::format(L"Songs{}", GetCurrentProcessId())}
    {
        std::filesystem::remove_all(path);
        std::filesystem::create_directories(path);
    }
    ~SongFolder()
    {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }

    [[nodiscard]] std::filesystem::path Save(const std::filesystem::path& name, const std::string& text) const
    {
        std::filesystem::create_directories((path / name).parent_path());
        std::ofstream{path / name, std::ios::binary} << text;
        return path / name;
    }

    std::filesystem::path path;
};

} // namespace

TEST_CLASS(PlayQueueTests)
{
public:
    TEST_METHOD(PlaysInOrderAndEnds)
    {
        PlayQueue queue = QueueOf(4);
        Assert::IsFalse(queue.Present().has_value());
        Assert::IsTrue(PlayAll(queue) == std::vector<int64_t>{1, 2, 3, 4});
        Assert::IsTrue(queue.Previous() == 3);
        Assert::IsFalse(queue.Next().has_value());
        PlayQueue empty;
        Assert::IsFalse(empty.First() || empty.Next() || empty.Previous() || empty.Following());
    }

    TEST_METHOD(RepeatsAllOrOne)
    {
        PlayQueue queue = QueueOf(3);
        queue.SetRepeat(Repeat::All);
        Assert::IsTrue(PlayAll(queue, 7) == std::vector<int64_t>{1, 2, 3, 1, 2, 3, 1});
        Assert::IsTrue(queue.Previous() == 3);
        queue.SetRepeat(Repeat::One);
        Assert::IsTrue(PlayAll(queue, 3) == std::vector<int64_t>{1, 1, 1});
        // The button goes on nevertheless.
        Assert::IsTrue(queue.Next() == 2);
        queue.MarkUnreadable(1);
        Assert::IsTrue(queue.Following() == 2);
    }

    TEST_METHOD(ShufflePlaysEachSongOnce)
    {
        PlayQueue queue = QueueOf(30);
        queue.Select(12);
        queue.Shuffle(5);
        const std::vector<int64_t> played = PlayAll(queue);
        Assert::AreEqual(size_t{29}, std::set<int64_t>(played.begin(), played.end()).size());
        Assert::AreEqual(size_t{29}, played.size());
        Assert::IsFalse(std::ranges::is_sorted(played));
        Assert::IsFalse(std::ranges::count(played, 12) > 0);
        // The user still sees the usual order, and can return to it.
        Assert::AreEqual(int64_t{1}, queue.Songs().front().id);
        queue.Select(7);
        queue.StopShuffling();
        Assert::IsTrue(queue.Next() == 8);
    }

    TEST_METHOD(AddedSongsJoinTheOnesThatAreLeft)
    {
        PlayQueue queue = QueueOf(3);
        queue.Shuffle(1);
        queue.Select(*queue.First());
        const int64_t planned = *queue.Next();
        queue.Add({L"C:\\Music\\new.mp3", L"C:\\Music\\newer.mp3"});
        Assert::IsTrue(queue.Next() == planned);
        Assert::AreEqual(size_t{4}, PlayAll(queue).size());
    }

    TEST_METHOD(RemovingKeepsThePlace)
    {
        PlayQueue queue = QueueOf(5);
        queue.Select(3);
        queue.Remove(1);
        Assert::IsTrue(queue.Next() == 4 && queue.Previous() == 2);
        queue.Remove(3);
        Assert::IsFalse(queue.Present().has_value());
        Assert::IsTrue(queue.Following() == 4 && queue.Previous() == 2);
        queue.Remove(4);
        queue.Remove(5);
        Assert::IsFalse(queue.Following().has_value());
    }

    TEST_METHOD(ArrangingChangesWhatComesNext)
    {
        PlayQueue queue = QueueOf(4);
        queue.Select(2);
        queue.Arrange({4, 2, 1, 3});
        Assert::IsTrue(queue.Next() == 1 && queue.Previous() == 4);
        queue.Shuffle(3);
        const std::optional<int64_t> planned = queue.Next();
        queue.Arrange({1, 2, 3, 4});
        Assert::IsTrue(queue.Next() == planned);
    }

    TEST_METHOD(UnreadableSongsAreLeftOut)
    {
        PlayQueue queue = QueueOf(4);
        queue.SetRepeat(Repeat::All);
        queue.Select(1);
        queue.MarkUnreadable(2);
        queue.MarkUnreadable(4);
        Assert::IsTrue(queue.Next() == 3);
        queue.Select(3);
        Assert::IsTrue(queue.Next() == 1);
        // Never runs in circles if nothing is left.
        queue.MarkUnreadable(1);
        queue.MarkUnreadable(3);
        Assert::IsFalse(queue.Next() || queue.Previous() || queue.First());
    }
};

TEST_CLASS(PlaylistTests)
{
public:
    TEST_METHOD(ReadsWhatOtherPlayersWrite)
    {
        const Playlist list =
            ReadPlaylist("\xEF\xBB\xBF#EXTM3U\r\n#EXTINF:123,Somebody - Something\r\n"
                         "Album\\Gr\xC3\xBC\xC3\x9F"
                         "e.mp3\r\n\r\n  ..\\other.flac  \nD:\\Far\\away.wav\nhttps://radio.example/live\n",
                         L"C:\\Music\\Lists\\mine.m3u8");
        Assert::AreEqual(size_t{3}, list.songs.size());
        Assert::AreEqual(L"C:\\Music\\Lists\\Album\\Grüße.mp3", list.songs[0].c_str());
        Assert::AreEqual(L"C:\\Music\\other.flac", list.songs[1].c_str());
        Assert::AreEqual(L"D:\\Far\\away.wav", list.songs[2].c_str());
        Assert::AreEqual(1, list.leftOut);
        Assert::IsTrue(ReadPlaylist("", L"C:\\empty.m3u8").songs.empty());
        // Old files are not UTF-8.
        Assert::AreEqual(size_t{1}, ReadPlaylist("Caf\xE9.mp3", L"C:\\old.m3u").songs.size());
    }

    TEST_METHOD(WrittenListsReadTheSame)
    {
        const SongFolder folder;
        const std::filesystem::path file = folder.path / L"Liste ü.m3u8";
        const std::vector<std::filesystem::path> songs{folder.path / L"a.mp3",
                                                       folder.path / L"in" / L"日本.flac",
                                                       folder.path / L"#1.mp3", L"D:\\Elsewhere\\b.wav"};
        const auto save = [&] {
            const auto error = SavePlaylist(songs, file);
            Assert::IsFalse(error.has_value(), error ? error->Message().c_str() : L"");
        };
        save();
        // Also in the place of an old one.
        save();
        const auto read = LoadPlaylist(file);
        Assert::IsTrue(read.HasValue() && read.Value().songs == songs);
        const std::string text = WritePlaylist(songs, file);
        Assert::IsTrue(text.find("\r\na.mp3\r\n") != std::string::npos);
        Assert::IsFalse(LoadPlaylist(folder.path / L"missing.m3u8").HasValue());
        Assert::IsTrue(SavePlaylist(songs, folder.path / L"no folder" / L"x.m3u8").has_value());
    }

    TEST_METHOD(FoldersAndListsBecomeSongs)
    {
        const SongFolder folder;
        for (const wchar_t* name :
             {L"10.mp3", L"2.MP3", L"cover.jpg", L"B\\1.flac", L"A\\1.wav", L"A\\deep\\1.wma"})
        {
            (void)folder.Save(name, "x");
        }
        const auto list = folder.Save(L"list.m3u8", "B\\1.flac\nhttp://example.org/a.mp3\n");
        const FoundSongs found = FindSongs({folder.path, list, L"Z:\\single.ogg"}, {});
        std::vector<std::wstring> names;
        for (const auto& song : found.songs)
        {
            names.push_back(song.lexically_relative(folder.path).wstring());
        }
        const std::vector<std::wstring> wanted{L"2.MP3",     L"10.mp3",    L"A\\1.wav", L"A\\deep\\1.wma",
                                               L"B\\1.flac", L"B\\1.flac", L""};
        Assert::IsTrue(names == wanted);
        Assert::AreEqual(1, found.leftOut);
        Assert::IsTrue(found.errors.empty());
        Assert::AreEqual(size_t{1}, FindSongs({folder.path / L"missing.m3u8"}, {}).errors.size());
        std::stop_source stop;
        stop.request_stop();
        Assert::IsTrue(FindSongs({folder.path}, stop.get_token()).songs.empty());
    }
};

} // namespace mirrie::tests
