#pragma once

// A station profile: one type of station, such as an AC wallbox or a DC
// fast charger, with its connectors and their power. Every station is
// started with a profile, and the page shows the profiles to choose from.
//
//   StationProfile "dc-50-multi", DC, 50 kW, ocpp1.6
//     Connector 1   ccs2      50 kW
//     Connector 2   chademo   50 kW
//     Connector 3   type2     43 kW    an AC connector on a DC station
//
// The rules of a profile are here; where a profile comes from, a file or a
// test, is not. Names such as "dc", "ccs2" and "ocpp1.6" are the words of
// the profile files and of the API; the parse_ functions turn them into
// values and the _name functions back.
//

#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace ev_charging::domain
{
    // The current of a station: "ac" or "dc".
    //
    enum class Current
    {
        ac,
        dc
    };

    // The plug of a connector: "type2" (AC), "ccs2" (DC) or "chademo" (DC).
    // The current of a connector comes from its type, so a DC station may
    // have an AC connector.
    //
    enum class ConnectorType
    {
        type2,
        ccs2,
        chademo
    };

    // The OCPP version a station speaks, named as the subprotocol of its
    // WebSocket connection: "ocpp1.6" (OCPP 1.6J) or "ocpp2.0.1".
    //
    enum class Protocol
    {
        ocpp_1_6,
        ocpp_2_0_1
    };

    // The longest profile id, in characters.
    //
    constexpr std::size_t longest_profile_id = 32;

    // The longest title of a profile, in characters, so it fits a line of
    // the page.
    //
    constexpr std::size_t longest_profile_title = 100;

    // One connector of a station: one car charges on it at a time.
    //
    struct Connector
    {
        int id = 0;                                 // 1, 2, 3 ... in the order of the connectors
        ConnectorType type = ConnectorType::type2;  // The plug
        double max_power_kw = 0;                    // The most power of this connector, in kW, above zero
    };

    // One type of station.
    //
    struct StationProfile
    {
        std::string id;                          // "ac-22-type2": a-z, 0-9 and "-", 1 to 32 characters
        std::string title;                       // The name the page shows, UTF-8, 1 to 100 characters
        Current current = Current::ac;           // The current of the station
        double max_station_power_kw = 0;         // The power of the whole station, shared by its connectors, in kW
        Protocol protocol = Protocol::ocpp_1_6;  // The OCPP version the station speaks
        std::vector<Connector> connectors;       // At least one; ids 1, 2, 3 ... without gaps
    };

    // A field of a profile that breaks its rule. what() is the message for
    // a person, "<field>: <what is wrong>", for example
    //
    //   connectors[1].max_power_kw: 0 is not above zero
    //
    class ProfileError : public std::runtime_error
    {
    public:
        // Makes the error of a field: the name of the field and what is
        // wrong with its value.
        //
        ProfileError( const std::string& field, const std::string& reason );

        // The name of the field, for example "current" or
        // "connectors[0].type".
        //
        const std::string& field() const;

    private:
        std::string field_;
    };

    // The name of a field of the connector at a place in the list,
    // counted from 0 as in JSON: connector_field( 1, "type" ) is
    // "connectors[1].type".
    //
    std::string connector_field( std::size_t place, std::string_view name );

    // Turns "ac" or "dc" into the current. Throws ProfileError for the
    // field "current" otherwise.
    //
    Current parse_current( std::string_view text );

    // Turns "type2", "ccs2" or "chademo" into the type of the connector at
    // a place in the list. Throws ProfileError for its field "type"
    // otherwise.
    //
    ConnectorType parse_connector_type( std::size_t place, std::string_view text );

    // Turns "ocpp1.6" or "ocpp2.0.1" into the protocol. Throws ProfileError
    // for the field "protocol" otherwise.
    //
    Protocol parse_protocol( std::string_view text );

    // The words of the values, as the files and the API write them.
    //
    std::string_view current_name( Current current );
    std::string_view connector_type_name( ConnectorType type );
    std::string_view protocol_name( Protocol protocol );

    // Checks the rules of a profile that its values alone cannot keep: the
    // id and the title, a power above zero, and connectors with the ids
    // 1, 2, 3 ... Throws ProfileError for the first field that breaks its
    // rule.
    //
    void check_station_profile( const StationProfile& profile );
}  // namespace ev_charging::domain
