#pragma once

// The events of a station: what a station tells the service over its
// connection, in words that do not depend on the OCPP version. The OCPP
// library reads the messages of a station into these events and writes
// them back as messages, so the rest of the service handles OCPP 1.6J and
// OCPP 2.0.1 stations the same way.
//
//   BootNotification     -->  StationBooted          the station started
//   Heartbeat            -->  StationHeartbeat       the station is alive
//   StatusNotification   -->  ConnectorStateChanged  a connector, or the
//                                                    whole station, changed
//

#include <optional>
#include <string>
#include <string_view>
#include <variant>

namespace ev_charging::domain
{
    // The station started on a new connection and said who made it.
    //
    struct StationBooted
    {
        std::string vendor;                           // The maker of the station, UTF-8
        std::string model;                            // The model of the station, UTF-8
        std::optional<std::string> serial_number;     // The serial number of the station, when it has one
        std::optional<std::string> firmware_version;  // The version of its firmware, when it says
    };

    // The station is alive. It sends a heartbeat every interval of seconds
    // that the service gave it at the start.
    //
    struct StationHeartbeat
    {
    };

    // The state of a connector, as the station reports it.
    //
    enum class ConnectorState
    {
        available,             // Free: a car can start charging
        preparing,             // A car is plugged in or a driver is identified, no energy yet
        charging,              // Energy flows to the car
        suspended_by_car,      // The car takes no energy for now
        suspended_by_station,  // The station gives no energy for now
        finishing,             // The session ended, the car is still plugged in
        reserved,              // Kept for one driver
        unavailable,           // Taken out of use
        faulted                // Broken: it does not charge
    };

    // The error of a connector that the station reports with its state.
    //
    enum class ConnectorError
    {
        none,                 // No error
        connector_lock,       // The plug cannot be locked or unlocked
        car_communication,    // The station cannot talk to the car
        ground_failure,       // A ground fault
        high_temperature,     // Too hot
        internal,             // An error inside the station
        local_list_conflict,  // The list of the drivers of the station is in conflict
        other,                // Another error
        over_current,         // Too much current
        over_voltage,         // Too high voltage
        power_meter,          // The meter fails
        power_switch,         // The power switch fails
        card_reader,          // The reader of the cards of drivers fails
        reset,                // The station cannot reset
        under_voltage,        // Too low voltage
        weak_signal           // The wireless connection of the station is weak
    };

    // The connector id that stands for the whole station.
    //
    constexpr int whole_station_connector_id = 0;

    // A connector, or the whole station, changed its state.
    //
    struct ConnectorStateChanged
    {
        int connector_id = whole_station_connector_id;  // 1, 2, 3 ... a connector; 0 the whole station
        ConnectorState state = ConnectorState::available;
        ConnectorError error = ConnectorError::none;
        std::optional<std::string> info{};  // A note of the station, UTF-8, when it gives one
    };

    // Any event of a station.
    //
    using StationEvent = std::variant<StationBooted, StationHeartbeat, ConnectorStateChanged>;

    // The word of a connector state, as the API and the log write it:
    // "available", "suspended_by_car" ...
    //
    std::string_view connector_state_name( ConnectorState state );
}  // namespace ev_charging::domain
