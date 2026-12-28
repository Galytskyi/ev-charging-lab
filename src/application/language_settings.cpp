#include "application/language_settings.h"

#include <algorithm>
#include <utility>

namespace ev_charging::application
{
    namespace
    {
        // The setting of a start for the available languages.
        //
        domain::LanguageSetting initial_setting( const std::vector<std::string>& available )
        {
            domain::LanguageSetting setting;
            for ( const std::string_view code : initial_allowed_languages )
            {
                if ( std::find( available.begin(), available.end(), code ) != available.end() )
                {
                    setting.allowed.emplace_back( code );
                }
            }

            const bool english_allowed =
                std::find( setting.allowed.begin(), setting.allowed.end(), domain::english ) != setting.allowed.end();
            setting.default_language =
                english_allowed || setting.allowed.empty() ? std::string( domain::english ) : setting.allowed.front();

            return setting;
        }
    }  // namespace

    LanguageSettings::LanguageSettings( std::vector<std::string> available )
        : available_( std::move( available ) ), setting_( initial_setting( available_ ) )
    {
    }

    Languages LanguageSettings::languages() const
    {
        const std::lock_guard<std::mutex> lock( mutex_ );

        return Languages{ available_, setting_ };
    }

    domain::LanguageCheck LanguageSettings::change( const domain::LanguageSetting& setting )
    {
        const domain::LanguageCheck check = domain::check_language_setting( setting, available_ );
        if ( check.problem == domain::LanguageProblem::none )
        {
            const std::lock_guard<std::mutex> lock( mutex_ );
            setting_ = setting;
        }

        return check;
    }
}  // namespace ev_charging::application
