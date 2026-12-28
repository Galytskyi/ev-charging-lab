#pragma once

// The list of the stations of the service, in memory, and what happens to
// a station when it talks or keeps silent:
//
//   add                  the service puts a new station in the list: "starting",
//                        while the list holds fewer than its most stations
//   remove               the station could not be started, or its program
//                        has ended after a stop, and goes
//   begin_stop           an administrator stops the station: "stopping",
//                        and its token is no longer accepted
//   apply( event )       the station booted, sent a heartbeat or reported
//                        a connector; the list takes the time of the clock
//   check_timeouts       a thread of the service asks every second; a
//                        station silent for too long becomes "failed" or
//                        "offline"
//   stations, find       the stations as the API shows them
//   events_of            the event log of a station: what happened to it,
//                        newest first
//
// Every change above writes an event to the log of its station, in the
// same lock as the change: the start, each boot, each change of the state
// of the station or of a connector, a lost heartbeat and a stop. The log
// is part of the record of the station and goes with it.
//
// The list is shared by the threads of the connections, the thread of the
// timeouts and the threads of the API, so one mutex guards it. Under the
// mutex the list only reads and changes its records, event logs included:
// it writes nothing to the network or the log of the service, and gives
// the caller what changed to write it after the mutex is free.
//

#include "application/clock.h"
#include "application/station_event_log.h"
#include "domain/station_events.h"
#include "domain/station_location.h"
#include "domain/station_log_event.h"
#include "domain/station_profile.h"
#include "domain/station_state.h"

#include <cstddef>
#include <limits>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ev_charging::application
{
    // The limit of a list without a limit: no list ever holds this many.
    //
    constexpr std::size_t unlimited_stations = std::numeric_limits<std::size_t>::max();

    // One connector of a station with the state its station reported last.
    //
    struct StationConnector
    {
        int id = 0;                                                          // 1, 2, 3 ... as in the profile
        domain::ConnectorType type = domain::ConnectorType::type2;           // The plug, from the profile
        domain::ConnectorState state = domain::ConnectorState::unavailable;  // Unavailable until the station reports it
    };

    // A station as the service shows it. Its token is not here: it stays
    // in the list, and only token_of gives it.
    //
    struct Station
    {
        std::string id;                                   // "st-7f3a"
        std::string name;                                 // "station-01"
        std::string profile_id;                           // "ac-22-type2"
        std::optional<domain::StationLocation> location;  // The place on the map; none when not given
        domain::StationState state = domain::StationState::starting;
        TimePoint created_at;                        // When the service put it in the list
        std::optional<TimePoint> last_heartbeat_at;  // The last heartbeat; none before the first one
        std::vector<StationConnector> connectors;    // In the order of the profile
    };

    // A change of the state of a station, for the log.
    //
    struct StateChange
    {
        std::string station_id;
        domain::StationState from = domain::StationState::starting;
        domain::StationState to = domain::StationState::starting;
    };

    // What came of putting a station in the list.
    //
    enum class AddResult
    {
        added,          // The station is in the list, "starting"
        id_taken,       // Another station has the id; nothing changed
        name_taken,     // Another station has the name; nothing changed
        limit_reached,  // The list holds its most stations already; nothing changed
    };

    // What came of a request to stop a station.
    //
    enum class StopResult
    {
        stopping,   // The station was in another state and is "stopping" now
        not_found,  // No station has the id; nothing changed
        busy,       // The station is "stopping" already; nothing changed
    };

    // The outcome of a request to stop a station.
    //
    struct StopOutcome
    {
        StopResult result = StopResult::not_found;
        std::optional<StateChange> change;  // When stopping: the change of its state, for the log
        std::optional<Station> station;     // When stopping: the station as it became "stopping"
    };

    // What an event of a station led to, for its answer and for the log.
    //
    struct EventOutcome
    {
        TimePoint time;                     // When the list took the event: the time of the answer
        bool boot_accepted = false;         // For a boot: true when the service accepts it
        bool unknown_connector = false;     // For a connector state: the station has no such connector
        std::optional<StateChange> change;  // The new state of the station, when it changed
    };

    // The stations of the service.
    //
    class StationList
    {
    public:
        // Makes an empty list that takes the time from the clock and holds
        // at most max_stations stations; without it the list has no limit.
        // The clock must outlive the list.
        //
        explicit StationList( const IClock& clock, std::size_t max_stations = unlimited_stations );

        // Puts a new station in the list, "starting", with the connectors
        // of its profile and the place given. id is the id the station
        // connects with, token the secret it signs in with. The use case
        // that starts a station always gives a place; a test may leave it
        // out. The id, the name and the limit are checked and the station
        // is added under one lock, so two requests with the same name, or
        // two requests for the last free place, cannot both get in. Every
        // station in the list counts, whatever its state, until it leaves
        // the list.
        //
        AddResult
        add( const std::string& id,
             const std::string& name,
             const std::string& token,
             const domain::StationProfile& profile,
             const std::optional<domain::StationLocation>& location = std::nullopt );

        // Takes the station with the id out of the list. Returns false
        // when no station has the id.
        //
        bool remove( std::string_view id );

        // Every station, in the order they were added.
        //
        std::vector<Station> stations() const;

        // The station with the id, or nothing.
        //
        std::optional<Station> find( std::string_view id ) const;

        // The token of the station with the id, or nothing when no station
        // has the id or the station is "stopping": from the request to
        // stop it on, the station can no longer connect, and its open
        // connection is closed. Only the check of a connection needs it.
        //
        std::optional<std::string> token_of( std::string_view id ) const;

        // Makes the station with the id "stopping", unless it is already;
        // it stays in the list, and counts for its limit, until remove.
        // The state is checked and changed under one lock, so of two
        // requests to stop the same station only one gets "stopping".
        //
        StopOutcome begin_stop( std::string_view id );

        // Makes every station that is not "stopping" yet "stopping", as
        // begin_stop does, and gives the change of each, in the order of
        // the list.
        //
        std::vector<StateChange> begin_stop_all();

        // Applies an event of the station with the id, at the time of the
        // clock. Any event is a message of the station and keeps it alive;
        // a boot is accepted in every state but "failed"; a heartbeat sets
        // last_heartbeat_at; a connector state changes that connector,
        // while connector 0, the whole station, changes no connector.
        // Gives nothing when no station has the id.
        //
        std::optional<EventOutcome> apply( std::string_view station_id, const domain::StationEvent& event );

        // Applies the timeouts at the time of the clock: a station without
        // a boot accepted 30 s after it was added becomes "failed", an
        // online station silent for 30 s becomes "offline". Gives every
        // change.
        //
        std::vector<StateChange> check_timeouts();

        // The event log of the station with the id, newest first, or
        // nothing when no station has the id.
        //
        std::optional<std::vector<domain::StationLogEvent>> events_of( std::string_view id ) const;

    private:
        // A station with what the list keeps of it apart from the API.
        //
        struct Record
        {
            Station station;
            std::string token;
            std::optional<TimePoint> last_message_at;  // The last message of any kind; none before the first
            StationEventLog events;                    // What happened to the station, its last events
        };

        const IClock& clock_;
        const std::size_t max_stations_;  // The most records the list holds
        mutable std::mutex mutex_;        // Guards records_
        std::vector<Record> records_;
    };
}  // namespace ev_charging::application
