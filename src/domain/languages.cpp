#include "domain/languages.h"

#include <algorithm>
#include <iterator>

namespace ev_charging::domain
{
    namespace
    {
        // Every code of ISO 639-1 that is in use, sorted, so a code is
        // found by a binary search. The codes the standard withdrew, such
        // as "sh", are not here.
        //
        constexpr std::string_view language_codes[] = {
            "aa", "ab", "ae", "af", "ak", "am", "an", "ar", "as", "av", "ay", "az", "ba", "be", "bg", "bi", "bm",
            "bn", "bo", "br", "bs", "ca", "ce", "ch", "co", "cr", "cs", "cu", "cv", "cy", "da", "de", "dv", "dz",
            "ee", "el", "en", "eo", "es", "et", "eu", "fa", "ff", "fi", "fj", "fo", "fr", "fy", "ga", "gd", "gl",
            "gn", "gu", "gv", "ha", "he", "hi", "ho", "hr", "ht", "hu", "hy", "hz", "ia", "id", "ie", "ig", "ii",
            "ik", "io", "is", "it", "iu", "ja", "jv", "ka", "kg", "ki", "kj", "kk", "kl", "km", "kn", "ko", "kr",
            "ks", "ku", "kv", "kw", "ky", "la", "lb", "lg", "li", "ln", "lo", "lt", "lu", "lv", "mg", "mh", "mi",
            "mk", "ml", "mn", "mr", "ms", "mt", "my", "na", "nb", "nd", "ne", "ng", "nl", "nn", "no", "nr", "nv",
            "ny", "oc", "oj", "om", "or", "os", "pa", "pi", "pl", "ps", "pt", "qu", "rm", "rn", "ro", "ru", "rw",
            "sa", "sc", "sd", "se", "sg", "si", "sk", "sl", "sm", "sn", "so", "sq", "sr", "ss", "st", "su", "sv",
            "sw", "ta", "te", "tg", "th", "ti", "tk", "tl", "tn", "to", "tr", "ts", "tt", "tw", "ty", "ug", "uk",
            "ur", "uz", "ve", "vi", "vo", "wa", "wo", "xh", "yi", "yo", "za", "zh", "zu" };
    }  // namespace

    bool is_language_code( const std::string_view text )
    {
        return std::binary_search( std::begin( language_codes ), std::end( language_codes ), text );
    }

    LanguageCheck check_language_setting( const LanguageSetting& setting, const std::vector<std::string>& available )
    {
        const auto contains = []( const std::vector<std::string>& codes, const std::string& code )
        {
            return std::find( codes.begin(), codes.end(), code ) != codes.end();
        };

        if ( setting.allowed.empty() )
        {
            return { LanguageProblem::nothing_allowed, "" };
        }

        std::vector<std::string> seen;
        for ( const std::string& code : setting.allowed )
        {
            if ( !contains( available, code ) )
            {
                return { LanguageProblem::allowed_not_available, code };
            }
            if ( contains( seen, code ) )
            {
                return { LanguageProblem::allowed_twice, code };
            }
            seen.push_back( code );
        }

        if ( !contains( setting.allowed, setting.default_language ) )
        {
            return { LanguageProblem::default_not_allowed, setting.default_language };
        }

        return {};
    }
}  // namespace ev_charging::domain
