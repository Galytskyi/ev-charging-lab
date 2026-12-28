// Tests the rules of a station profile: the words of the current, the
// connector types and the protocols, the id, the title, the powers and the
// ids of the connectors. A broken rule here breaks every station of the
// type, so each rule has a test of its own, and each error must name its
// field.
//

#include "domain/station_profile.h"

#include <gtest/gtest.h>
#include <limits>
#include <string>
#include <vector>

namespace
{
    using ev_charging::domain::check_station_profile;
    using ev_charging::domain::Connector;
    using ev_charging::domain::ConnectorType;
    using ev_charging::domain::Current;
    using ev_charging::domain::ProfileError;
    using ev_charging::domain::Protocol;
    using ev_charging::domain::StationProfile;

    // A valid profile like the built-in dc-50-multi: a DC station with an
    // AC connector of Type 2, and a power that is not a whole number.
    //
    StationProfile valid_profile()
    {
        StationProfile profile;
        profile.id = "dc-50-multi";
        profile.title = "DC fast charger, CCS2, CHAdeMO and Type 2, 50 kW";
        profile.current = Current::dc;
        profile.max_station_power_kw = 50;
        profile.protocol = Protocol::ocpp_1_6;
        profile.connectors = {
            Connector{ 1, ConnectorType::ccs2, 50 },
            Connector{ 2, ConnectorType::chademo, 50 },
            Connector{ 3, ConnectorType::type2, 43.5 } };

        return profile;
    }

    // The message of the error the check of the profile gives, or "no
    // error".
    //
    std::string check_error( const StationProfile& profile )
    {
        try
        {
            check_station_profile( profile );
        }
        catch ( const ProfileError& error )
        {
            return error.what();
        }

        return "no error";
    }

    // The words of the files turn into values and back.
    //
    TEST( StationProfile, ReadsTheWordsOfCurrentTypeAndProtocol )
    {
        EXPECT_EQ( ev_charging::domain::parse_current( "ac" ), Current::ac );
        EXPECT_EQ( ev_charging::domain::parse_current( "dc" ), Current::dc );
        EXPECT_EQ( ev_charging::domain::parse_connector_type( 0, "type2" ), ConnectorType::type2 );
        EXPECT_EQ( ev_charging::domain::parse_connector_type( 0, "ccs2" ), ConnectorType::ccs2 );
        EXPECT_EQ( ev_charging::domain::parse_connector_type( 0, "chademo" ), ConnectorType::chademo );
        EXPECT_EQ( ev_charging::domain::parse_protocol( "ocpp1.6" ), Protocol::ocpp_1_6 );
        EXPECT_EQ( ev_charging::domain::parse_protocol( "ocpp2.0.1" ), Protocol::ocpp_2_0_1 );

        EXPECT_EQ( ev_charging::domain::current_name( Current::dc ), "dc" );
        EXPECT_EQ( ev_charging::domain::connector_type_name( ConnectorType::chademo ), "chademo" );
        EXPECT_EQ( ev_charging::domain::protocol_name( Protocol::ocpp_2_0_1 ), "ocpp2.0.1" );
    }

    // A current other than ac or dc is refused, in another case too.
    //
    TEST( StationProfile, RefusesAnUnknownCurrent )
    {
        EXPECT_THROW( ev_charging::domain::parse_current( "AC" ), ProfileError );
        try
        {
            ev_charging::domain::parse_current( "three-phase" );
            FAIL() << "the current was taken";
        }
        catch ( const ProfileError& error )
        {
            EXPECT_EQ( error.field(), "current" );
            EXPECT_STREQ( error.what(), "current: \"three-phase\" is not a current (ac, dc)" );
        }
    }

    // A connector type other than type2, ccs2 and chademo is refused, and
    // the error names the place of the connector.
    //
    TEST( StationProfile, RefusesAnUnknownConnectorType )
    {
        try
        {
            ev_charging::domain::parse_connector_type( 2, "gbt" );
            FAIL() << "the type was taken";
        }
        catch ( const ProfileError& error )
        {
            EXPECT_EQ( error.field(), "connectors[2].type" );
            EXPECT_STREQ( error.what(), "connectors[2].type: \"gbt\" is not a connector type (type2, ccs2, chademo)" );
        }
    }

    // The protocol is the name of the subprotocol: "ocpp1.6j" is not one.
    //
    TEST( StationProfile, RefusesAnUnknownProtocol )
    {
        try
        {
            ev_charging::domain::parse_protocol( "ocpp1.6j" );
            FAIL() << "the protocol was taken";
        }
        catch ( const ProfileError& error )
        {
            EXPECT_EQ( error.field(), "protocol" );
        }
    }

    // A valid profile passes; a DC station may have an AC connector.
    //
    TEST( StationProfile, TakesAValidProfileWithAnAcConnectorOnADcStation )
    {
        EXPECT_EQ( check_error( valid_profile() ), "no error" );
    }

    // The title may hold letters of any language; its length is counted in
    // characters, so 100 Ukrainian letters, 200 bytes, still fit.
    //
    TEST( StationProfile, TakesATitleInUkrainianAndFrench )
    {
        StationProfile profile = valid_profile();
        profile.title = "Зарядна станція біля вокзалу, Київ";
        EXPECT_EQ( check_error( profile ), "no error" );

        profile.title = "Borne rapide à côté de l'église, Genève";
        EXPECT_EQ( check_error( profile ), "no error" );

        profile.title.clear();
        for ( int letter = 0; letter < 100; ++letter )
        {
            profile.title += "ї";
        }
        EXPECT_EQ( check_error( profile ), "no error" );

        profile.title += "é";
        EXPECT_EQ( check_error( profile ), "title: the title has 101 characters, and must have 1 to 100" );
    }

    // An empty title and a title that is not UTF-8 are refused.
    //
    TEST( StationProfile, RefusesAnEmptyOrBrokenTitle )
    {
        StationProfile profile = valid_profile();
        profile.title = "";
        EXPECT_EQ( check_error( profile ), "title: the title has 0 characters, and must have 1 to 100" );

        profile.title = "Station \xC3";
        EXPECT_EQ( check_error( profile ), "title: the value is not valid UTF-8 text" );
    }

    // The id is 1 to 32 characters of a-z, 0-9 and "-".
    //
    TEST( StationProfile, RefusesAnIdOutsideItsRule )
    {
        const std::string rule = " is not a profile id (1-32 characters of a-z, 0-9 and -)";
        StationProfile profile = valid_profile();

        const std::vector<std::string> wrong_ids = { "", "AC-22", "ac 22", "ac_22", "станція", std::string( 33, 'a' ) };
        for ( const std::string& id : wrong_ids )
        {
            profile.id = id;
            EXPECT_EQ( check_error( profile ), "id: \"" + id + "\"" + rule ) << id;
        }

        profile.id = std::string( 32, 'a' );
        EXPECT_EQ( check_error( profile ), "no error" );
    }

    // The power of the station must be above zero.
    //
    TEST( StationProfile, RefusesAStationPowerThatIsNotAboveZero )
    {
        StationProfile profile = valid_profile();
        profile.max_station_power_kw = 0;
        EXPECT_EQ( check_error( profile ), "max_station_power_kw: 0 is not above zero" );

        profile.max_station_power_kw = -7.4;
        EXPECT_EQ( check_error( profile ), "max_station_power_kw: -7.4 is not above zero" );

        profile.max_station_power_kw = std::numeric_limits<double>::quiet_NaN();
        EXPECT_NE( check_error( profile ), "no error" );

        profile.max_station_power_kw = 0.1;
        EXPECT_EQ( check_error( profile ), "no error" );
    }

    // The power of each connector must be above zero, and the error names
    // the connector.
    //
    TEST( StationProfile, RefusesAConnectorPowerThatIsNotAboveZero )
    {
        StationProfile profile = valid_profile();
        profile.connectors[1].max_power_kw = 0;
        EXPECT_EQ( check_error( profile ), "connectors[1].max_power_kw: 0 is not above zero" );

        profile.connectors[1].max_power_kw = std::numeric_limits<double>::infinity();
        EXPECT_NE( check_error( profile ), "no error" );
    }

    // A station has at least one connector.
    //
    TEST( StationProfile, RefusesAStationWithoutConnectors )
    {
        StationProfile profile = valid_profile();
        profile.connectors.clear();
        EXPECT_EQ( check_error( profile ), "connectors: the station has no connectors" );
    }

    // The connector ids are 1, 2, 3 ... in order: a gap, a repeat, a start
    // other than 1 and another order are refused.
    //
    TEST( StationProfile, RefusesConnectorIdsWithAGapARepeatOrAnotherOrder )
    {
        StationProfile profile = valid_profile();
        profile.connectors[2].id = 4;
        EXPECT_EQ(
            check_error( profile ),
            "connectors[2].id: 4 is not 3: the connectors have the ids 1, 2, 3 ... in their order" );

        profile = valid_profile();
        profile.connectors[1].id = 1;
        EXPECT_EQ(
            check_error( profile ),
            "connectors[1].id: 1 is not 2: the connectors have the ids 1, 2, 3 ... in their order" );

        profile = valid_profile();
        profile.connectors[0].id = 0;
        EXPECT_NE( check_error( profile ), "no error" );

        profile = valid_profile();
        profile.connectors[0].id = 2;
        profile.connectors[1].id = 1;
        EXPECT_NE( check_error( profile ), "no error" );
    }
}  // namespace
