#include "Styles/StyleCatalog.h"

#include <algorithm>
#include <array>

#include "Styles/AbyssRules.h"
#include "Styles/AuroraRules.h"
#include "Styles/DatamoshRules.h"
#include "Styles/FerrofluidRules.h"
#include "Styles/FractalRules.h"
#include "Styles/GrowthRules.h"
#include "Styles/HorizonRules.h"
#include "Styles/LiquidCrystalRules.h"
#include "Styles/MeltRules.h"
#include "Styles/SignalRules.h"
#include "Styles/SpectrogramRules.h"
#include "Styles/WarRules.h"
#include "Styles/WormholeRules.h"

namespace mirrie
{

namespace
{

template <typename Rules> std::unique_ptr<StyleRules> Create(uint64_t seed)
{
    return std::make_unique<Rules>(seed);
}

constexpr std::array Styles{Style{StyleId::Aurora, L"Aurora", &Create<AuroraRules>},
                            Style{StyleId::Wormhole, L"Wormhole", &Create<WormholeRules>},
                            Style{StyleId::Melt, L"Melt", &Create<MeltRules>},
                            Style{StyleId::LiquidCrystal, L"Liquid Crystal", &Create<LiquidCrystalRules>},
                            Style{StyleId::Growth, L"Growth", &Create<GrowthRules>},
                            Style{StyleId::FractalDive, L"Fractal Dive", &Create<FractalRules>},
                            Style{StyleId::Signal, L"Signal", &Create<SignalRules>},
                            Style{StyleId::EventHorizon, L"Event Horizon", &Create<HorizonRules>},
                            Style{StyleId::WarInSpace, L"War in Space", &Create<WarRules>},
                            Style{StyleId::Spectrogram, L"Spectrogram", &Create<SpectrogramRules>},
                            Style{StyleId::Ferrofluid, L"Ferrofluid", &Create<FerrofluidRules>},
                            Style{StyleId::Abyss, L"Abyss", &Create<AbyssRules>},
                            Style{StyleId::Datamosh, L"Datamosh", &Create<DatamoshRules>}};

} // namespace

std::span<const Style> AllStyles() noexcept
{
    return Styles;
}

const Style& StyleWith(StyleId id) noexcept
{
    return *std::ranges::find(Styles, id, &Style::id);
}

std::optional<StyleId> FindStyle(std::wstring_view name) noexcept
{
    const auto style = std::ranges::find(Styles, name, &Style::name);
    return style == Styles.end() ? std::nullopt : std::optional{style->id};
}

} // namespace mirrie
