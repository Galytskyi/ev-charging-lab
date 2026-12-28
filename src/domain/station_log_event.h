#pragma once

// An event of the log of a station: one thing that happened to a station,
// kept so that an operator sees how the station came to its state, not
// only the state itself. Each event says when it happened, what kind of
// thing it was, and the state before and after it:
//
//   kind                 what happened                                  from -> to
//   started              the service put the station in its list        (none) -> starting
//   boot_notification    the station sent BootNotification              starting -> online
//   state_changed        another message changed the state              offline -> online
//   heartbeat_lost       an online station kept silent for too long     online -> offline
//   boot_timeout         no boot was accepted in time                   starting -> failed
//   connector_changed    a connector reported a new state               unavailable -> available
//   stop_requested       an administrator stops the station             online -> stopping
//
// The states are those of the station, or of one connector for
// connector_changed. A boot is written even when it changes nothing, such
// as the boot of a failed station, which the service refuses: then from
// and to are the same.
//
// The event is a value: the time comes from whoever writes it, never from
// a clock here.
//

#include "domain/station_events.h"
#include "domain/station_state.h"

#include <chrono>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

namespace ev_charging::domain
{
    // What kind of thing happened to the station; the table above shows
    // each kind.
    //
    enum class LogEventKind
    {
        started,
        boot_notification,
        state_changed,
        heartbeat_lost,
        boot_timeout,
        connector_changed,
        stop_requested
    };

    // A state an event names: of the station, or of a connector.
    //
    using LoggedState = std::variant<StationState, ConnectorState>;

    // One event of the log of a station.
    //
    struct StationLogEvent
    {
        std::chrono::system_clock::time_point time;  // When it happened, in UTC
        LogEventKind kind = LogEventKind::started;
        std::string station_id;                   // "st-7f3a"
        std::optional<int> connector_id;          // For connector_changed: 1, 2, 3 ...; none for the station
        std::optional<LoggedState> from;          // The state before; none for started
        LoggedState to = StationState::starting;  // The state after
    };

    // The word of a kind, as the API writes it: "started",
    // "boot_notification", "heartbeat_lost" ...
    //
    std::string_view log_event_kind_name( LogEventKind kind );

    // The word of a state, as the API writes it: "online" for a station,
    // "available" for a connector.
    //
    std::string_view logged_state_name( const LoggedState& state );
}  // namespace ev_charging::domain
