// Reads the profile of the station from JSON text: the fields one by one,
// each with the type it must have, then the rules of a profile from
// domain, the same rules the service checks in its profile files.
//

#include "profile_text.h"

#include "domain/utf8_text.h"

#include <climits>
#include <cstdint>
#include <nlohmann/json.hpp>
#include <string>
#include <utility>
#include <vector>

namespace ev_charging::station
{
    namespace
    {
        // Reads the fields of one JSON object of the profile and names the
        // field when one is missing or of another type. prefix is put
        // before the names of the fields, "connectors[0]." for a
        // connector.
        //
        class FieldReader
        {
        public:
            FieldReader( const nlohmann::json& object, std::string prefix )
                : object_( object ), prefix_( std::move( prefix ) )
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
                if ( value.is_number_unsigned() && value.get<std::uint64_t>() <= static_cast<std::uint64_t>( INT_MAX ) )
                {
                    return static_cast<int>( value.get<std::uint64_t>() );
                }
                if ( value.is_number_integer() && !value.is_number_unsigned() && value.get<std::int64_t>() >= INT_MIN )
                {
                    return static_cast<int>( value.get<std::int64_t>() );
                }

                throw error( name, "the value must be a whole number" );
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

            ProfileTextError error( const std::string& name, const std::string& reason ) const
            {
                return ProfileTextError( prefix_ + name + ": " + reason );
            }

            const nlohmann::json& object_;
            std::string prefix_;
        };

        // The connectors of the list "connectors", each one an object.
        //
        std::vector<domain::Connector> read_connectors( const nlohmann::json& connectors )
        {
            std::vector<domain::Connector> result;
            for ( std::size_t place = 0; place < connectors.size(); ++place )
            {
                const std::string name = "connectors[" + std::to_string( place ) + "]";
                const nlohmann::json& item = connectors[place];
                if ( !item.is_object() )
                {
                    throw ProfileTextError( name + ": a connector must be an object in { }" );
                }

                const FieldReader fields( item, name + "." );
                domain::Connector connector;
                connector.id = fields.whole_number( "id" );
                connector.type = domain::parse_connector_type( place, fields.text( "type" ) );
                connector.max_power_kw = fields.number( "max_power_kw" );
                result.push_back( connector );
            }

            return result;
        }
    }  // namespace

    domain::StationProfile read_profile_text( const std::string_view text )
    {
        if ( !domain::is_valid_utf8( text ) )
        {
            throw ProfileTextError( "the value is not valid UTF-8 text" );
        }

        nlohmann::json document;
        try
        {
            document = nlohmann::json::parse( text );
        }
        catch ( const nlohmann::json::parse_error& error )
        {
            throw ProfileTextError( std::string( "the value is not valid JSON: " ) + error.what() );
        }

        if ( !document.is_object() )
        {
            throw ProfileTextError( "the value must be one JSON object in { }" );
        }

        const FieldReader fields( document, "" );
        const int version = fields.whole_number( "schema_version" );
        if ( version != profile_schema_version )
        {
            throw ProfileTextError(
                "schema_version: " + std::to_string( version ) + " is not a version this station reads (" +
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
            profile.connectors = read_connectors( fields.list( "connectors" ) );
            domain::check_station_profile( profile );
        }
        catch ( const domain::ProfileError& error )
        {
            throw ProfileTextError( error.what() );
        }

        return profile;
    }
}  // namespace ev_charging::station
