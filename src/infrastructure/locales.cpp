#include "infrastructure/locales.h"

#include "domain/languages.h"
#include "domain/utf8_text.h"
#include "infrastructure/paths.h"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <nlohmann/json.hpp>
#include <optional>
#include <string_view>
#include <system_error>

namespace ev_charging::infrastructure
{
    namespace
    {
        // The extension of a translation file, compared exactly.
        //
        constexpr std::string_view locale_extension = ".json";

        // The language the name of the file gives: the name without
        // ".json", which must be a code of ISO 639-1.
        //
        std::optional<std::string> language_of_name( const std::filesystem::path& path )
        {
            if ( path.extension() != path_from_utf8( locale_extension ) )
            {
                return std::nullopt;
            }

            const std::string code = path_to_utf8( path.stem() );
            if ( !domain::is_language_code( code ) )
            {
                return std::nullopt;
            }

            return code;
        }

        // The problem of the field "schema_version" of the file, or empty
        // when it is locale_schema_version.
        //
        std::string version_problem( const nlohmann::json& document )
        {
            const std::string expected = std::to_string( locale_schema_version );
            const auto field = document.find( "schema_version" );
            if ( field == document.end() )
            {
                return "schema_version is missing; this service reads " + expected;
            }
            if ( field->is_number_unsigned() )
            {
                const auto version = field->get<std::uint64_t>();
                if ( version == static_cast<std::uint64_t>( locale_schema_version ) )
                {
                    return "";
                }

                return "schema_version is " + std::to_string( version ) + ", not " + expected;
            }
            if ( field->is_number_integer() )
            {
                return "schema_version is " + std::to_string( field->get<std::int64_t>() ) + ", not " + expected;
            }

            return "schema_version is not a whole number; this service reads " + expected;
        }

        // The bytes of a file, or nothing when it cannot be read.
        //
        std::optional<std::string> read_bytes( const std::filesystem::path& path )
        {
            std::ifstream stream( path, std::ios::binary );
            if ( !stream.is_open() )
            {
                return std::nullopt;
            }

            std::string content( ( std::istreambuf_iterator<char>( stream ) ), std::istreambuf_iterator<char>() );
            if ( stream.bad() )
            {
                return std::nullopt;
            }

            return content;
        }

        // The line of the log about a file that is skipped.
        //
        std::string skipped_line( const std::filesystem::path& path, const std::string& problem )
        {
            return "translation file " + path_to_utf8( path ) + " is skipped: " + problem;
        }
    }  // namespace

    std::string locale_file_problem( const LocaleFile& file )
    {
        if ( !language_of_name( file.path ) )
        {
            return "the name must be an ISO 639-1 code and " + std::string( locale_extension ) + ", such as en" +
                   std::string( locale_extension );
        }
        if ( !domain::is_valid_utf8( file.content ) )
        {
            return "the file is not valid UTF-8 text";
        }

        nlohmann::json document;
        try
        {
            document = nlohmann::json::parse( file.content );
        }
        catch ( const nlohmann::json::exception& )
        {
            return "the file is not valid JSON";
        }
        if ( !document.is_object() )
        {
            return "the file must hold one JSON object in { }";
        }

        return version_problem( document );
    }

    Locales read_locales( const std::filesystem::path& folder )
    {
        Locales result;

        // The paths come sorted, so the lines of the log come in the same
        // order every time, whatever order the system lists the folder in.
        std::vector<std::filesystem::path> paths;
        std::error_code error;
        for ( std::filesystem::directory_iterator entry( folder, error ), end; !error && entry != end;
              entry.increment( error ) )
        {
            if ( entry->path().extension() == path_from_utf8( locale_extension ) && entry->is_regular_file( error ) )
            {
                paths.push_back( entry->path() );
            }
        }
        if ( error )
        {
            result.problems.push_back(
                "the folder of translations " + path_to_utf8( folder ) +
                " does not exist or cannot be read, so no language is available" );
            return result;
        }
        std::sort( paths.begin(), paths.end() );

        for ( const std::filesystem::path& path : paths )
        {
            const std::optional<std::string> content = read_bytes( path );
            if ( !content )
            {
                result.problems.push_back( skipped_line( path, "the file cannot be read" ) );
                continue;
            }

            const std::string problem = locale_file_problem( LocaleFile{ path, *content } );
            if ( !problem.empty() )
            {
                result.problems.push_back( skipped_line( path, problem ) );
                continue;
            }

            result.languages.push_back( *language_of_name( path ) );
        }
        std::sort( result.languages.begin(), result.languages.end() );

        return result;
    }
}  // namespace ev_charging::infrastructure
