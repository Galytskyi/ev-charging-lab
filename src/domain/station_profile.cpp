#include "domain/station_profile.h"

#include "domain/utf8_text.h"

#include <cmath>
#include <sstream>

namespace ev_charging::domain
{
    namespace
    {
        // A number as a person writes it: "7.4", "0", "-1".
        //
        std::string number_text( const double number )
        {
            std::ostringstream text;
            text << number;

            return text.str();
        }

        // A text value in quotes, as it was given, so an empty value and
        // spaces are seen too.
        //
        std::string quoted( const std::string_view text )
        {
            return "\"" + std::string( text ) + "\"";
        }

        // True for the characters of a profile id: a-z, 0-9 and "-". The id
        // is ASCII on purpose: it is a file name and a word of the API.
        //
        bool is_id_character( const char character )
        {
            return ( character >= 'a' && character <= 'z' ) || ( character >= '0' && character <= '9' ) ||
                   character == '-';
        }

        // Throws ProfileError for the field when the power is not a number
        // above zero. A power of infinity or "not a number" is refused too.
        //
        void check_power( const std::string& field, const double power )
        {
            if ( !std::isfinite( power ) || power <= 0 )
            {
                throw ProfileError( field, number_text( power ) + " is not above zero" );
            }
        }

        // Throws ProfileError when the id is empty, too long or has a
        // character other than a-z, 0-9 and "-".
        //
        void check_id( const std::string& id )
        {
            const std::string rule =
                " is not a profile id (1-" + std::to_string( longest_profile_id ) + " characters of a-z, 0-9 and -)";
            if ( id.empty() || id.size() > longest_profile_id )
            {
                throw ProfileError( "id", quoted( id ) + rule );
            }

            for ( const char character : id )
            {
                if ( !is_id_character( character ) )
                {
                    throw ProfileError( "id", quoted( id ) + rule );
                }
            }
        }

        // Throws ProfileError when the title is not valid UTF-8, or has
        // no characters or more than longest_profile_title.
        //
        void check_title( const std::string& title )
        {
            if ( !is_valid_utf8( title ) )
            {
                throw ProfileError( "title", "the value is not valid UTF-8 text" );
            }

            const std::size_t characters = count_characters( title );
            if ( characters == 0 || characters > longest_profile_title )
            {
                throw ProfileError(
                    "title",
                    "the title has " + std::to_string( characters ) + " characters, and must have 1 to " +
                        std::to_string( longest_profile_title ) );
            }
        }

        // Throws ProfileError when there are no connectors, when their ids
        // are not 1, 2, 3 ... or when a power is not above zero.
        //
        void check_connectors( const std::vector<Connector>& connectors )
        {
            if ( connectors.empty() )
            {
                throw ProfileError( "connectors", "the station has no connectors" );
            }

            for ( std::size_t place = 0; place < connectors.size(); ++place )
            {
                const Connector& connector = connectors[place];

                // The ids are the places counted from 1: 1, 2, 3 ...
                const auto expected_id = static_cast<int>( place + 1 );
                if ( connector.id != expected_id )
                {
                    throw ProfileError(
                        connector_field( place, "id" ),
                        std::to_string( connector.id ) + " is not " + std::to_string( expected_id ) +
                            ": the connectors have the ids 1, 2, 3 ... in their order" );
                }

                check_power( connector_field( place, "max_power_kw" ), connector.max_power_kw );
            }
        }
    }  // namespace

    ProfileError::ProfileError( const std::string& field, const std::string& reason )
        : std::runtime_error( field + ": " + reason ), field_( field )
    {
    }

    const std::string& ProfileError::field() const
    {
        return field_;
    }

    std::string connector_field( const std::size_t place, const std::string_view name )
    {
        return "connectors[" + std::to_string( place ) + "]." + std::string( name );
    }

    Current parse_current( const std::string_view text )
    {
        for ( const Current current : { Current::ac, Current::dc } )
        {
            if ( text == current_name( current ) )
            {
                return current;
            }
        }

        throw ProfileError( "current", quoted( text ) + " is not a current (ac, dc)" );
    }

    ConnectorType parse_connector_type( const std::size_t place, const std::string_view text )
    {
        for ( const ConnectorType type : { ConnectorType::type2, ConnectorType::ccs2, ConnectorType::chademo } )
        {
            if ( text == connector_type_name( type ) )
            {
                return type;
            }
        }

        throw ProfileError(
            connector_field( place, "type" ), quoted( text ) + " is not a connector type (type2, ccs2, chademo)" );
    }

    Protocol parse_protocol( const std::string_view text )
    {
        for ( const Protocol protocol : { Protocol::ocpp_1_6, Protocol::ocpp_2_0_1 } )
        {
            if ( text == protocol_name( protocol ) )
            {
                return protocol;
            }
        }

        throw ProfileError( "protocol", quoted( text ) + " is not a protocol (ocpp1.6, ocpp2.0.1)" );
    }

    std::string_view current_name( const Current current )
    {
        switch ( current )
        {
            case Current::ac:
                return "ac";
            case Current::dc:
                return "dc";
        }

        // Not reached: the switch names every value.
        return "";
    }

    std::string_view connector_type_name( const ConnectorType type )
    {
        switch ( type )
        {
            case ConnectorType::type2:
                return "type2";
            case ConnectorType::ccs2:
                return "ccs2";
            case ConnectorType::chademo:
                return "chademo";
        }

        // Not reached: the switch names every value.
        return "";
    }

    std::string_view protocol_name( const Protocol protocol )
    {
        switch ( protocol )
        {
            case Protocol::ocpp_1_6:
                return "ocpp1.6";
            case Protocol::ocpp_2_0_1:
                return "ocpp2.0.1";
        }

        // Not reached: the switch names every value.
        return "";
    }

    void check_station_profile( const StationProfile& profile )
    {
        check_id( profile.id );
        check_title( profile.title );
        check_power( "max_station_power_kw", profile.max_station_power_kw );
        check_connectors( profile.connectors );
    }
}  // namespace ev_charging::domain
