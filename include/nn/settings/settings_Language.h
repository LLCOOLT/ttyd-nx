#pragma once

// nn::settings languages from the NintendoSDK.

namespace nn {
namespace settings {

enum Language {
    Language_Japanese,
    Language_AmericanEnglish,
    Language_French,
    Language_German,
    Language_Italian,
    Language_Spanish,
    Language_Chinese,
    Language_Korean,
    Language_Dutch,
    Language_Portuguese,
    Language_Russian,
    Language_Taiwanese,
    Language_BritishEnglish,
    Language_CanadianFrench,
    Language_LatinAmericanSpanish,
    Language_SimplifiedChinese,
    Language_TraditionalChinese,
    Language_BrazilianPortuguese,
};

/** An IETF language tag ("ja", "en-US", ...). */
struct LanguageCode {
    char string[8];

    static LanguageCode Make(Language language);  // import
};

}  // namespace settings
}  // namespace nn
