#include "pch.h"
#include "Views/QueuePanel.h"

#include "Language/Texts.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Themes/ThemeResource.h"
#include "Themes/Icons.h"

namespace mirrie
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using winrt::Windows::Foundation::IInspectable;

namespace
{

constexpr const wchar_t* ErrorContext = L"Queue";

// The list only moves these around. Two songs with the same name stay two.
struct Entry : winrt::implements<Entry, IInspectable>
{
    explicit Entry(int64_t song) noexcept : id{song} {}

    const int64_t id;
};

int64_t IdOf(IInspectable const& entry)
{
    return winrt::get_self<Entry>(entry)->id;
}

void Name(UIElement const& element, const wchar_t* name)
{
    Automation::AutomationProperties::SetName(element, name);
    ToolTipService::SetToolTip(element, winrt::box_value(winrt::hstring{name}));
}

const wchar_t* NameOf(Repeat repeat)
{
    const Texts& texts = CurrentTexts();
    return repeat == Repeat::Off   ? texts.repeatOff()
           : repeat == Repeat::All ? texts.repeatAll()
                                   : texts.repeatOne();
}

} // namespace

QueuePanel::QueuePanel(PlaybackViewModel& playback, slipway::IconProvider& icons,
                       slipway::ErrorReporter& errors, Actions actions)
    : m_playback{playback}, m_icons{icons}, m_errors{errors}
{
    CreateList();
    const FrameworkElement header = CreateHeader(std::move(actions));
    RowDefinition top;
    top.Height(GridLengthHelper::Auto());
    m_panel.RowDefinitions().Append(top);
    m_panel.RowDefinitions().Append(RowDefinition{});
    m_panel.Width(slipway::ThemeResource<double>(L"QueueWidth"));
    m_panel.Height(slipway::ThemeResource<double>(L"QueueHeight"));
    Grid::SetRow(m_list, 1);
    m_panel.Children().Append(header);
    m_panel.Children().Append(m_list);
    Update();
    if (const auto present = std::ranges::find(m_shown, m_playback.Queue().Present().value_or(0));
        present != m_shown.end())
    {
        m_list.ScrollIntoView(m_list.Items().GetAt(static_cast<uint32_t>(present - m_shown.begin())),
                              ScrollIntoViewAlignment::Leading);
    }
}

FrameworkElement QueuePanel::Element() const
{
    return m_panel;
}

FrameworkElement QueuePanel::CreateHeader(Actions actions)
{
    const Texts& texts = CurrentTexts();
    const auto button = [&](const wchar_t* name, slipway::IconName icon, std::function<void()> click) {
        Button created;
        created.Style(slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"ToolbarButtonStyle"));
        created.Content(slipway::CreateIcon(m_icons.Get(icon), L"RowIconSize"));
        Name(created, name);
        created.Click(
            [this, click = std::move(click)](auto&&, auto&&) { m_errors.Guard(ErrorContext, click); });
        return created;
    };
    m_name = slipway::CreateText(texts.queue(), L"TopicNameStyle");
    m_shuffle.Style(slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"ToolbarToggleStyle"));
    m_shuffle.Content(slipway::CreateIcon(m_icons.Get(Icon::Shuffle), L"RowIconSize"));
    Name(m_shuffle, texts.shuffle());
    m_shuffle.Click([this](auto&&, auto&&) {
        m_errors.Guard(ErrorContext, [&] { m_playback.SetShuffled(m_shuffle.IsChecked().Value()); });
    });
    m_repeat = button(texts.repeatOff(), Icon::Repeat, [this] { m_playback.ChangeRepeat(); });
    m_repeatIcon = m_repeat.Content().as<Image>();

    Grid header;
    header.ColumnDefinitions().Append(ColumnDefinition{});
    header.Children().Append(m_name);
    int column = 1;
    for (const Primitives::ButtonBase& element : std::initializer_list<Primitives::ButtonBase>{
             m_shuffle, m_repeat, button(texts.addSongs(), Icon::Add, std::move(actions.addSongs)),
             button(texts.savePlaylist(), Icon::SavePlaylist, std::move(actions.savePlaylist))})
    {
        ColumnDefinition definition;
        definition.Width(GridLengthHelper::Auto());
        header.ColumnDefinitions().Append(definition);
        Grid::SetColumn(element, column++);
        header.Children().Append(element);
    }
    return header;
}

void QueuePanel::CreateList()
{
    m_list.ItemTemplate(slipway::ThemeResource<DataTemplate>(L"QueuedSongTemplate"));
    m_list.ItemContainerStyle(slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"QueuedSongStyle"));
    m_list.SelectionMode(ListViewSelectionMode::None);
    m_list.IsItemClickEnabled(true);
    m_list.CanReorderItems(true);
    m_list.CanDragItems(true);
    m_list.AllowDrop(true);
    Automation::AutomationProperties::SetName(m_list, CurrentTexts().queue());
    m_list.ItemClick([this](auto&&, ItemClickEventArgs const& args) {
        m_errors.Guard(ErrorContext, [&] { m_playback.Play(IdOf(args.ClickedItem())); });
    });
    m_list.ContainerContentChanging([this](auto&&, ContainerContentChangingEventArgs const& args) {
        m_errors.Guard(ErrorContext, [&] { Fill(args); });
    });
    m_list.DragItemsCompleted([this](auto&&, auto&&) { m_errors.Guard(ErrorContext, [&] { TakeOrder(); }); });
    m_list.KeyDown([this](auto&&, Input::KeyRoutedEventArgs const& args) {
        m_errors.Guard(ErrorContext, [&] {
            const auto row = args.OriginalSource().try_as<ListViewItem>();
            if (args.Key() == winrt::Windows::System::VirtualKey::Delete && row)
            {
                args.Handled(true);
                m_playback.Remove(IdOf(m_list.ItemFromContainer(row)));
            }
        });
    });
}

void QueuePanel::Fill(ContainerContentChangingEventArgs const& args)
{
    if (args.InRecycleQueue())
    {
        return;
    }
    const int64_t id = IdOf(args.Item());
    const QueuedSong* const song = m_playback.Queue().Find(id);
    if (!song)
    {
        return;
    }
    const Primitives::SelectorItem row = args.ItemContainer();
    const auto content = row.ContentTemplateRoot().as<Grid>();
    const winrt::hstring name{song->file.stem().wstring()};
    content.FindName(L"SongName").as<TextBlock>().Text(name);
    Automation::AutomationProperties::SetName(row, name);
    ToolTipService::SetToolTip(row, winrt::box_value(winrt::hstring{song->file.wstring()}));
    const auto remove = content.FindName(L"RemoveButton").as<Button>();
    // Rows are used again for other songs.
    if (!remove.Content())
    {
        remove.Content(slipway::CreateIcon(m_icons.Get(Icon::Remove), L"QueueIconSize"));
        content.FindName(L"PlayingIcon").as<Image>().Source(m_icons.Get(Icon::Play));
        Name(remove, CurrentTexts().removeSong());
        remove.Click([this](IInspectable const& sender, auto&&) {
            m_errors.Guard(ErrorContext,
                           [&] { m_playback.Remove(IdOf(sender.as<FrameworkElement>().DataContext())); });
        });
    }
    Mark(row, id);
    args.Handled(true);
}

void QueuePanel::Mark(Primitives::SelectorItem const& row, int64_t id) const
{
    const auto content = row.ContentTemplateRoot().as<Grid>();
    const QueuedSong* const song = m_playback.Queue().Find(id);
    content.FindName(L"PlayingIcon").as<Image>().Opacity(m_playback.Queue().Present() == id ? 1 : 0);
    content.FindName(L"SongName")
        .as<TextBlock>()
        .Opacity(song && song->isUnreadable ? slipway::ThemeResource<double>(L"DisabledOpacity") : 1);
}

void QueuePanel::TakeOrder()
{
    m_shown.clear();
    for (IInspectable const& item : m_list.Items())
    {
        m_shown.push_back(IdOf(item));
    }
    m_playback.Arrange(m_shown);
}

void QueuePanel::ShowSongs()
{
    std::vector<int64_t> ids;
    for (const QueuedSong& song : m_playback.Queue().Songs())
    {
        ids.push_back(song.id);
    }
    if (ids == m_shown)
    {
        return;
    }
    const auto items = m_list.Items();
    if (ids.size() + 1 == m_shown.size())
    {
        // One is gone. The others keep their place on the screen.
        const auto gone = std::ranges::mismatch(m_shown, ids).in1;
        items.RemoveAt(static_cast<uint32_t>(gone - m_shown.begin()));
    }
    else
    {
        std::vector<IInspectable> entries;
        for (const int64_t id : ids)
        {
            entries.push_back(winrt::make<Entry>(id));
        }
        items.ReplaceAll(entries);
    }
    m_shown = std::move(ids);
}

void QueuePanel::Update()
{
    const PlayQueue& queue = m_playback.Queue();
    ShowSongs();
    for (uint32_t index = 0; index < m_shown.size(); ++index)
    {
        // Only the rows that are visible have an element.
        if (const auto row = m_list.ContainerFromIndex(static_cast<int32_t>(index)).try_as<ListViewItem>();
            row && row.ContentTemplateRoot())
        {
            Mark(row, m_shown[index]);
        }
    }
    m_name.Text(std::format(L"{} ({})", CurrentTexts().queue(), m_shown.size()));
    m_shuffle.IsChecked(queue.IsShuffled());
    m_repeatIcon.Source(m_icons.Get(queue.RepeatMode() == Repeat::One ? Icon::RepeatOne : Icon::Repeat));
    m_repeatIcon.Opacity(
        queue.RepeatMode() == Repeat::Off ? slipway::ThemeResource<double>(L"DisabledOpacity") : 1);
    Name(m_repeat, NameOf(queue.RepeatMode()));
}

} // namespace mirrie
