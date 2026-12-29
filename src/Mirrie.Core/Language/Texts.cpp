#include "Language/Texts.h"

#include <wil/result.h>

#include "Slipway.Core/Language/Language.h"

namespace mirrie
{

const Texts& CurrentTexts() noexcept
{
    using enum slipway::LanguageId;
    switch (slipway::CurrentLanguage().id)
    {
    case English:
        return mirrie::English;
    case German:
        return mirrie::German;
    case Spanish:
        return mirrie::Spanish;
    case French:
        return mirrie::French;
    case Italian:
        return mirrie::Italian;
    case Portuguese:
        return mirrie::Portuguese;
    case Russian:
        return mirrie::Russian;
    case Chinese:
        return mirrie::Chinese;
    case Japanese:
        return mirrie::Japanese;
    case Korean:
        return mirrie::Korean;
    case Polish:
        return mirrie::Polish;
    case Dutch:
        return mirrie::Dutch;
    case Turkish:
        return mirrie::Turkish;
    case Ukrainian:
        return mirrie::Ukrainian;
    case Swedish:
        return mirrie::Swedish;
    case Czech:
        return mirrie::Czech;
    case Norwegian:
        return mirrie::Norwegian;
    case Finnish:
        return mirrie::Finnish;
    case Romanian:
        return mirrie::Romanian;
    case Indonesian:
        return mirrie::Indonesian;
    case Vietnamese:
        return mirrie::Vietnamese;
    case Hungarian:
        return mirrie::Hungarian;
    }
    FAIL_FAST();
}

} // namespace mirrie
