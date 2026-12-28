#include "infrastructure/station_profiles.h"

#include "domain/utf8_text.h"
#include "infrastructure/paths.h"

#include <algorithm>
#include <climits>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <map>
#include <nlohmann/json.hpp>
#include <system_error>
#include <tuple>
#include <utility>

namespace ev_charging::infrastructure
{
    namespace
    {
        // The extension of a profile file, compared exactly.
        //
        constexpr std::string_view profile_extension = ".json";

        // The start of every message about one file: "station profile
        // <path>: ".
        //
        std::string file_prefix( const std::filesystem::path& path )
        {
            return "station profile " + path_to_utf8( path ) + ": ";
        }

        // The error of one field of a file.
        //
        StationProfilesError
        field_error( const std::filesystem::path& path, const std::string& field, const std::string& reason )
        {
            return StationProfilesError( file_prefix( path ) + field + ": " + reason );
        }

        // Reads the fields of one JSON object of a file, each with the type
        // it must have, and names the file and the field when one is
        // missing or of another type. prefix is put before the names of the
        // fields, "connectors[0]." for a connector.
        //
        class FieldReader
        {
        public:
            FieldReader( const std::filesystem::path& path, const nlohmann::json& object, std::string prefix )
                : path_( path ), object_( object ), prefix_( std::move( prefix ) )
            {
            }

            // The value of a field that must be text.
            //
            std::string text( const std::string& name ) const
            {
                const nlohmann::json& value = field( name );
                if ( !value.is_string() )
                {
                    throw error( name, "the value must be text in quotes" );
                }

                return value.get<std::string>();
            }

            // The value of a field that must be a number, whole or not.
            //
            double number( const std::string& name ) const
            {
                const nlohmann::json& value = field( name );
                if ( !value.is_number() )
                {
                    throw error( name, "the value must be a number" );
                }

                return value.get<double>();
            }

            // The value of a field that must be a whole number that fits an
            // int.
            //
            int whole_number( const std::string& name ) const
            {
                const nlohmann::json& value = field( name );
                const std::string reason = "the value must be a whole number";
                if ( value.is_number_unsigned() )
                {
                    const auto number = value.get<std::uint64_t>();
                    if ( number > static_cast<std::uint64_t>( INT_MAX ) )
                    {
                        throw error( name, reason );
                    }

                    return static_cast<int>( number );
                }
                if ( value.is_number_integer() )
                {
                    const auto number = value.get<std::int64_t>();
                    if ( number < INT_MIN )
                    {
                        throw error( name, reason );
                    }

                    return static_cast<int>( number );
                }

                throw error( name, reason );
            }

            // The value of a field that must be a list.
            //
            const nlohmann::json& list( const std::string& name ) const
            {
                const nlohmann::json& value = field( name );
                if ( !value.is_array() )
                {
                    throw error( name, "the value must be a list in [ ]" );
                }

                return value;
            }

        private:
            // The value of a field that must be there.
            //
            const nlohmann::json& field( const std::string& name ) const
            {
                const auto found = object_.find( name );
                if ( found == object_.end() )
                {
                    throw error( name, "the field is missing" );
                }

                return *found;
            }

            StationProfilesError error( const std::string& name, const std::string& reason ) const
            {
                return field_error( path_, prefix_ + name, reason );
            }

            const std::filesystem::path& path_;
            const nlohmann::json& object_;
            std::string prefix_;
        };

        // The bytes of a file as JSON. Throws StationProfilesError when they
        // are not UTF-8, not JSON, or not one JSON object.
        //
        nlohmann::json parse_json_object( const ProfileFile& file )
        {
            if ( !domain::is_valid_utf8( file.content ) )
            {
                throw StationProfilesError( file_prefix( file.path ) + "the file is not valid UTF-8 text" );
            }

            nlohmann::json document;
            try
            {
                document = nlohmann::json::parse( file.content );
            }
            catch ( const nlohmann::json::parse_error& error )
            {
                throw StationProfilesError( file_prefix( file.path ) + "the file is not valid JSON: " + error.what() );
            }

            if ( !document.is_object() )
            {
                throw StationProfilesError( file_prefix( file.path ) + "the file must hold one JSON object in { }" );
            }

            return document;
        }

        // The connectors of the list "connectors", each one an object.
        //
        std::vector<domain::Connector>
        read_connectors( const std::filesystem::path& path, const nlohmann::json& connectors )
        {
            std::vector<domain::Connector> result;
            for ( std::size_t place = 0; place < connectors.size(); ++place )
            {
                const nlohmann::json& item = connectors[place];
                if ( !item.is_object() )
                {
                    throw field_error(
                        path, "connectors[" + std::to_string( place ) + "]", "a connector must be an object in { }" );
                }

                const FieldReader fields( path, item, "connectors[" + std::to_string( place ) + "]." );
                domain::Connector connector;
                connector.id = fields.whole_number( "id" );
                connector.type = domain::parse_connector_type( place, fields.text( "type" ) );
                connector.max_power_kw = fields.number( "max_power_kw" );
                result.push_back( connector );
            }

            return result;
        }

        // The order of the profiles: AC before DC, then the lower power of
        // the station first, then by id.
        //
        bool comes_before( const domain::StationProfile& left, const domain::StationProfile& right )
        {
            return std::tie( left.current, left.max_station_power_kw, left.id ) <
                   std::tie( right.current, right.max_station_power_kw, right.id );
        }

        // The bytes of a file. Throws StationProfilesError when it cannot
        // be read.
        //
        std::string read_bytes( const std::filesystem::path& path )
        {
            std::ifstream stream( path, std::ios::binary );
            std::string content( ( std::istreambuf_iterator<char>( stream ) ), std::istreambuf_iterator<char>() );
            if ( !stream.is_open() || stream.bad() )
            {
                throw StationProfilesError( file_prefix( path ) + "the file cannot be read" );
            }

            return content;
        }
    }  // namespace

    domain::StationProfile parse_station_profile( const ProfileFile& file )
    {
        const nlohmann::json document = parse_json_object( file );
        const FieldReader fields( file.path, document, "" );

        const int version = fields.whole_number( "schema_version" );
        if ( version != profile_schema_version )
        {
            throw field_error(
                file.path,
                "schema_version",
                std::to_string( version ) + " is not a version this service reads (" +
                    std::to_string( profile_schema_version ) + ")" );
        }

        domain::StationProfile profile;
        try
        {
            profile.id = fields.text( "id" );
            profile.title = fields.text( "title" );
            profile.current = domain::parse_current( fields.text( "current" ) );
            profile.max_station_power_kw = fields.number( "max_station_power_kw" );
            profile.protocol = domain::parse_protocol( fields.text( "protocol" ) );
            profile.connectors = read_connectors( file.path, fields.list( "connectors" ) );
            domain::check_station_profile( profile );
        }
        catch ( const domain::ProfileError& error )
        {
            throw StationProfilesError( file_prefix( file.path ) + error.what() );
        }

        // The id is checked by now: a-z, 0-9 and "-", so it compares with
        // the name of the file as it is.
        const std::string file_name = path_to_utf8( file.path.filename() );
        if ( file_name != profile.id + std::string( profile_extension ) )
        {
            throw field_error(
                file.path,
                "id",
                "\"" + profile.id + "\" must be the name of the file without " + std::string( profile_extension ) );
        }

        return profile;
    }

    std::vector<domain::StationProfile> parse_station_profiles( const std::vector<ProfileFile>& files )
    {
        std::vector<domain::StationProfile> profiles;
        std::map<std::string, std::filesystem::path> path_of_id;
        for ( const ProfileFile& file : files )
        {
            domain::StationProfile profile = parse_station_profile( file );

            const auto [first, added] = path_of_id.emplace( profile.id, file.path );
            if ( !added )
            {
                throw field_error(
                    file.path, "id", "\"" + profile.id + "\" is also the id of " + path_to_utf8( first->second ) );
            }

            profiles.push_back( std::move( profile ) );
        }

        std::sort( profiles.begin(), profiles.end(), comes_before );

        return profiles;
    }

    std::vector<domain::StationProfile> read_station_profiles( const std::filesystem::path& folder )
    {
        const std::string folder_text = "the folder of station profiles " + path_to_utf8( folder );

        // The paths come sorted, so the same folder gives the same first
        // error every time, whatever order the system lists it in.
        std::vector<std::filesystem::path> paths;
        std::error_code error;
        for ( std::filesystem::directory_iterator entry( folder, error ), end; !error && entry != end;
              entry.increment( error ) )
        {
            if ( entry->path().extension() == path_from_utf8( profile_extension ) && entry->is_regular_file( error ) )
            {
                paths.push_back( entry->path() );
            }
        }
        if ( error )
        {
            throw StationProfilesError( folder_text + " does not exist or cannot be read" );
        }
        if ( paths.empty() )
        {
            throw StationProfilesError(
                folder_text + " holds no profile; each profile is a file *" + std::string( profile_extension ) );
        }
        std::sort( paths.begin(), paths.end() );

        std::vector<ProfileFile> files;
        for ( const std::filesystem::path& path : paths )
        {
            files.push_back( ProfileFile{ path, read_bytes( path ) } );
        }

        return parse_station_profiles( files );
    }

    std::string station_profile_text( const domain::StationProfile& profile )
    {
        // An ordered object keeps the fields in the order of a file.
        nlohmann::ordered_json connectors = nlohmann::ordered_json::array();
        for ( const domain::Connector& connector : profile.connectors )
        {
            connectors.push_back(
                { { "id", connector.id },
                  { "type", domain::connector_type_name( connector.type ) },
                  { "max_power_kw", connector.max_power_kw } } );
        }

        const nlohmann::ordered_json document = {
            { "schema_version", profile_schema_version },
            { "id", profile.id },
            { "title", profile.title },
            { "current", domain::current_name( profile.current ) },
            { "max_station_power_kw", profile.max_station_power_kw },
            { "protocol", domain::protocol_name( profile.protocol ) },
            { "connectors", connectors } };

        return document.dump();
    }
}  // namespace ev_charging::infrastructure
