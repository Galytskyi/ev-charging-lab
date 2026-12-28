// Tests the settings of the station program: the four variables are read
// and checked, a missing or wrong one is refused with a message that names
// it, the profile is read from its JSON text with the rules of a profile,
// and the token never appears in a message.
//

#include "station_settings.h"

#include <gtest/gtest.h>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

namespace
{
    using ev_charging::station::read_station_settings;
    using ev_charging::station::SettingsError;
    using ev_charging::station::VariableReader;

    const std::string station_token = "test-station-token";  // evc: not a secret

    // The profile ac-22-type2 as the service passes it: two connectors of
    // the type type2.
    //
    const std::string ac_22_profile = R"({"schema_version": 1, "id": "ac-22-type2",
        "title": "AC charger, 2 × Type 2, 22 kW", "current": "ac", "max_station_power_kw": 44,
        "protocol": "ocpp1.6", "connectors": [{"id": 1, "type": "type2", "max_power_kw": 22},
        {"id": 2, "type": "type2", "max_power_kw": 22}]})";

    // Variables that are all right; a test changes or removes one.
    //
    std::map<std::string, std::string> good_variables()
    {
        return {
            { "EVC_STATION_ID", "st-7f3a" },
            { "EVC_SERVICE_URL", "ws://127.0.0.1:8080/stations/st-7f3a/connection" },
            { "EVC_STATION_TOKEN", station_token },
            { "EVC_STATION_PROFILE", ac_22_profile } };
    }

    // A reader of the variables given; a variable that is not there is
    // not set.
    //
    VariableReader reader_of( const std::map<std::string, std::string>& variables )
    {
        return [variables]( const std::string_view name ) -> std::optional<std::string>
        {
            const auto found = variables.find( std::string( name ) );
            if ( found == variables.end() )
            {
                return std::nullopt;
            }

            return found->second;
        };
    }

    // The message that refuses the variables; empty when they are read.
    //
    std::string refusal_of( const std::map<std::string, std::string>& variables )
    {
        try
        {
            read_station_settings( reader_of( variables ) );
        }
        catch ( const SettingsError& error )
        {
            return error.what();
        }

        return {};
    }

    // The variables with one of them set to a value.
    //
    std::map<std::string, std::string> with( const std::string& name, const std::string& value )
    {
        std::map<std::string, std::string> variables = good_variables();
        variables[name] = value;

        return variables;
    }

    TEST( StationSettings, ReadsEverySettingAndTheProfile )
    {
        const auto settings = read_station_settings( reader_of( good_variables() ) );
        EXPECT_EQ( settings.station_id, "st-7f3a" );
        EXPECT_EQ( settings.service_url, "ws://127.0.0.1:8080/stations/st-7f3a/connection" );
        EXPECT_EQ( settings.token, station_token );
        EXPECT_EQ( settings.profile.id, "ac-22-type2" );
        EXPECT_EQ( settings.profile.title, "AC charger, 2 × Type 2, 22 kW" );
        EXPECT_EQ( settings.profile.protocol, ev_charging::domain::Protocol::ocpp_1_6 );
        ASSERT_EQ( settings.profile.connectors.size(), 2u );
        EXPECT_EQ( settings.profile.connectors[1].id, 2 );
    }

    // A missing variable and an empty one are named in the message.
    //
    TEST( StationSettings, NamesAMissingOrEmptyVariable )
    {
        for ( const std::string name :
              { "EVC_STATION_ID", "EVC_SERVICE_URL", "EVC_STATION_TOKEN", "EVC_STATION_PROFILE" } )
        {
            std::map<std::string, std::string> variables = good_variables();
            variables.erase( name );
            EXPECT_EQ( refusal_of( variables ).rfind( name + " is not set; the station needs ", 0 ), 0u ) << name;

            EXPECT_EQ( refusal_of( with( name, "" ) ).rfind( name + ": the value is empty", 0 ), 0u ) << name;
        }
    }

    TEST( StationSettings, RefusesAWrongIdOrAddress )
    {
        EXPECT_EQ(
            refusal_of( with( "EVC_STATION_ID", "St 7" ) ),
            "EVC_STATION_ID: \"St 7\" is not a station id (a-z, 0-9 and -, 1 to 32 characters)" );
        EXPECT_NE( refusal_of( with( "EVC_STATION_ID", std::string( 33, 'a' ) ) ), "" );

        for ( const std::string url : { "http://127.0.0.1:8080/stations/st-7f3a/connection", "ws://", "st-7f3a" } )
        {
            EXPECT_EQ(
                refusal_of( with( "EVC_SERVICE_URL", url ) ).rfind( "EVC_SERVICE_URL: \"" + url + "\" is not", 0 ), 0u )
                << url;
        }
    }

    // A broken profile is refused with the field that is wrong, and a
    // profile of a protocol the station does not speak yet too.
    //
    TEST( StationSettings, RefusesABrokenProfileAndNamesTheField )
    {
        EXPECT_EQ(
            refusal_of( with( "EVC_STATION_PROFILE", R"({"schema_version": 1})" ) ),
            "EVC_STATION_PROFILE: id: the field is missing" );
        EXPECT_EQ(
            refusal_of( with( "EVC_STATION_PROFILE", R"({"schema_version": 2})" ) ),
            "EVC_STATION_PROFILE: schema_version: 2 is not a version this station reads (1)" );
        EXPECT_EQ(
            refusal_of( with( "EVC_STATION_PROFILE", "[]" ) ),
            "EVC_STATION_PROFILE: the value must be one JSON object in { }" );

        std::string zero_power = ac_22_profile;
        zero_power.replace( zero_power.find( "\"max_power_kw\": 22" ), 18, "\"max_power_kw\": 0" );
        EXPECT_EQ(
            refusal_of( with( "EVC_STATION_PROFILE", zero_power ) ),
            "EVC_STATION_PROFILE: connectors[0].max_power_kw: 0 is not above zero" );

        std::string ocpp_201 = ac_22_profile;
        ocpp_201.replace( ocpp_201.find( "ocpp1.6" ), 7, "ocpp2.0.1" );
        EXPECT_EQ(
            refusal_of( with( "EVC_STATION_PROFILE", ocpp_201 ) ),
            "EVC_STATION_PROFILE: protocol: ocpp2.0.1 is not spoken by this station yet; it speaks ocpp1.6" );
    }

    // The limit of the profile counts characters, not bytes: 32 767
    // letters "К" of two bytes each pass the limit and fail as JSON, one
    // more is too long.
    //
    TEST( StationSettings, LimitsTheProfileInCharacters )
    {
        std::string letters;
        for ( int count = 0; count < 32767; ++count )
        {
            letters += "К";
        }
        EXPECT_EQ(
            refusal_of( with( "EVC_STATION_PROFILE", letters ) )
                .rfind( "EVC_STATION_PROFILE: the value is not valid JSON", 0 ),
            0u );
        EXPECT_EQ(
            refusal_of( with( "EVC_STATION_PROFILE", letters + "К" ) ),
            "EVC_STATION_PROFILE: the profile is longer than 32767 characters" );
    }

    // No message shows the token, even when the token itself is wrong.
    //
    TEST( StationSettings, NeverShowsTheToken )
    {
        std::map<std::string, std::string> variables = good_variables();
        variables.erase( "EVC_STATION_PROFILE" );
        EXPECT_EQ( refusal_of( variables ).find( station_token ), std::string::npos );

        const VariableReader broken = []( const std::string_view name ) -> std::optional<std::string>
        {
            if ( name == "EVC_STATION_TOKEN" )
            {
                throw std::range_error( "not valid text" );
            }

            return good_variables()[std::string( name )];
        };
        try
        {
            read_station_settings( broken );
            FAIL() << "the token that is not text is taken";
        }
        catch ( const SettingsError& error )
        {
            EXPECT_EQ( std::string( error.what() ), "EVC_STATION_TOKEN: the value is not valid text" );
        }
    }
}  // namespace
