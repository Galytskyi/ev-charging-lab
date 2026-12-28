#pragma once

// The languages of the page as the service keeps them: the languages that
// are available, read once at startup, and the setting of the
// administrator, which GET /v1/languages gives and PUT /v1/languages
// changes.
//
//   available, from the translation files --> LanguageSettings
//       starts with allowed = en, uk and default = en, without a
//       language that is not available
//   languages()  --> what the service has now
//   change( setting ) --> the rules of the domain; the setting is kept
//                         only when it keeps them all
//
// The setting is kept in memory and is lost when the service stops; the
// next start begins again with en and uk. The requests of the server come
// on threads of their own, so a mutex guards the setting.
//

#include "domain/languages.h"

#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace ev_charging::application
{
    // The languages users may pick after a start, in this order, when they
    // are available.
    //
    constexpr std::string_view initial_allowed_languages[] = { "en", "uk" };

    // The languages of the service at one moment.
    //
    struct Languages
    {
        std::vector<std::string> available;  // The languages that have a translation file, as given at the start
        domain::LanguageSetting setting;     // What users may pick, and the default language
    };

    // The languages of the service and the setting of the administrator.
    //
    class LanguageSettings
    {
    public:
        // The available languages and the setting of a start:
        // initial_allowed_languages that are available, and English as
        // the default. When English is not available the default is the
        // first allowed language, and English when none is allowed: the
        // page has English texts of its own.
        //
        explicit LanguageSettings( std::vector<std::string> available );

        // The available languages and the setting now.
        //
        Languages languages() const;

        // The available languages; they never change after the start, so
        // they are read without the mutex.
        //
        const std::vector<std::string>& available() const
        {
            return available_;
        }

        // Takes the setting when it keeps the rules of the domain, and
        // gives the first rule it breaks; a setting that breaks one is not
        // kept, and the one before stays.
        //
        domain::LanguageCheck change( const domain::LanguageSetting& setting );

    private:
        const std::vector<std::string> available_;
        mutable std::mutex mutex_;         // Guards setting_
        domain::LanguageSetting setting_;  // Keeps the rules of the domain, unless no language is available
    };
}  // namespace ev_charging::application
