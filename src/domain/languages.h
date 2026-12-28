#pragma once

// The languages of the page: which language codes exist, and the rules of
// the setting of the administrator, the languages users may pick and the
// default language.
//
// A language is named by its code of ISO 639-1, two small Latin letters:
// "en" is English, "uk" Ukrainian, "de" German. The code names the
// translation file of the language, en.json, and is what the page and the
// API use for it.
//
//   available   the languages that have a translation file   en, uk, de
//   allowed     what users may pick, 1 or more of available  en, uk
//   default     the language of a user who picked none       en
//

#include <string>
#include <string_view>
#include <vector>

namespace ev_charging::domain
{
    // The setting of the administrator: the languages users may pick and
    // the default language, as codes.
    //
    struct LanguageSetting
    {
        std::vector<std::string> allowed;  // In the order the administrator gave
        std::string default_language;      // One of allowed
    };

    // The first rule of the setting that is broken.
    //
    enum class LanguageProblem
    {
        none,                   // The setting keeps every rule
        nothing_allowed,        // allowed is empty
        allowed_not_available,  // A code of allowed has no translation file
        allowed_twice,          // A code is in allowed more than once
        default_not_allowed     // default is not one of allowed
    };

    // The result of the check of a setting: the problem, and the code it is
    // about, empty for none and nothing_allowed.
    //
    struct LanguageCheck
    {
        LanguageProblem problem = LanguageProblem::none;
        std::string language;
    };
    // The language every text of the page exists in, and the one the page
    // falls back to for a text another language lacks.
    //
    constexpr std::string_view english = "en";

    // True when the text is a code of ISO 639-1 as it is written: "en",
    // "uk"; "EN", "eng", "xx" and "" are not.
    //
    bool is_language_code( std::string_view text );

    // Checks the setting against the languages that are available: allowed
    // holds 1 or more codes, each one of available and none twice, and
    // default is one of allowed. The codes of allowed are checked in their
    // order, so the first wrong code is the one named.
    //
    LanguageCheck check_language_setting( const LanguageSetting& setting, const std::vector<std::string>& available );
}  // namespace ev_charging::domain
