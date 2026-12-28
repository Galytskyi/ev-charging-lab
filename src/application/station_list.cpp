#include "application/station_list.h"

#include <algorithm>
#include <utility>
#include <variant>

namespace ev_charging::application
{
    namespace
    {
        // The connectors of a new station: those of its profile, each
        // unavailable until the station reports its state.
        //
        std::vector<StationConnector> connectors_of( const domain::StationProfile& profile )
        {
            std::vector<StationConnector> connectors;
            for ( const domain::Connector& connector : profile.connectors )
            {
                connectors.push_back( StationConnector{ connector.id, connector.type } );
            }

            return connectors;
        }

        // The state of the connector a change names, or nothing for
        // connector 0, the whole station, and for a connector the station
        // does not have.
        //
        std::optional<domain::ConnectorState> connector_state_of(
            const std::vector<StationConnector>& connectors,
            const domain::ConnectorStateChanged& change )
        {
            for ( const StationConnector& connector : connectors )
            {
                if ( connector.id == change.connector_id )
                {
                    return connector.state;
                }
            }

            return std::nullopt;
        }

        // Applies a connector state to the connectors of a station. Gives
        // false when the station has no connector with the id; connector 0,
        // the whole station, is known and changes no connector.
        //
        bool
        apply_connector_state( std::vector<StationConnector>& connectors, const domain::ConnectorStateChanged& change )
        {
            if ( change.connector_id == domain::whole_station_connector_id )
            {
                return true;
            }

            const auto connector = std::find_if(
                connectors.begin(),
                connectors.end(),
                [&change]( const StationConnector& candidate )
                {
                    return candidate.id == change.connector_id;
                } );
            if ( connector == connectors.end() )
            {
                return false;
            }

            connector->state = change.state;

            return true;
        }

        // An event of the station with the id, at the time given.
        //
        domain::StationLogEvent log_event(
            const TimePoint time,
            const domain::LogEventKind kind,
            const std::string& station_id,
            std::optional<domain::LoggedState> from,
            domain::LoggedState to,
            std::optional<int> connector_id = std::nullopt )
        {
            domain::StationLogEvent event;
            event.time = time;
            event.kind = kind;
            event.station_id = station_id;
            event.connector_id = connector_id;
            event.from = std::move( from );
            event.to = std::move( to );

            return event;
        }

        // What kind of event a timeout is: no boot in time makes a station
        // failed, a silent online station goes offline.
        //
        domain::LogEventKind timeout_kind( const domain::StationState next )
        {
            return next == domain::StationState::failed ? domain::LogEventKind::boot_timeout
                                                        : domain::LogEventKind::heartbeat_lost;
        }

        // The record of the station with the id in the records, or null:
        // a record that may be changed in a list that may be changed, and
        // a record to read in a list to read. The caller holds the mutex.
        //
        template <typename Records> auto* record_in( Records& records, const std::string_view id )
        {
            const auto record = std::find_if(
                records.begin(),
                records.end(),
                [id]( const auto& candidate )
                {
                    return candidate.station.id == id;
                } );

            return record == records.end() ? nullptr : &*record;
        }
    }  // namespace

    StationList::StationList( const IClock& clock, const std::size_t max_stations )
        : clock_( clock ), max_stations_( max_stations )
    {
    }

    AddResult StationList::add(
        const std::string& id,
        const std::string& name,
        const std::string& token,
        const domain::StationProfile& profile,
        const std::optional<domain::StationLocation>& location )
    {
        // The connectors are made before the mutex is taken: the mutex
        // guards only the records.
        Record record;
        record.station.id = id;
        record.station.name = name;
        record.station.profile_id = profile.id;
        record.station.location = location;
        record.station.created_at = clock_.now();
        record.station.connectors = connectors_of( profile );
        record.token = token;
        record.events.add( log_event(
            record.station.created_at,
            domain::LogEventKind::started,
            id,
            std::nullopt,
            domain::StationState::starting ) );

        const std::lock_guard<std::mutex> lock( mutex_ );
        if ( record_in( records_, id ) != nullptr )
        {
            return AddResult::id_taken;
        }

        const bool name_taken = std::any_of(
            records_.begin(),
            records_.end(),
            [&name]( const Record& candidate )
            {
                return candidate.station.name == name;
            } );
        if ( name_taken )
        {
            return AddResult::name_taken;
        }

        if ( records_.size() >= max_stations_ )
        {
            return AddResult::limit_reached;
        }
        records_.push_back( std::move( record ) );

        return AddResult::added;
    }

    bool StationList::remove( const std::string_view id )
    {
        const std::lock_guard<std::mutex> lock( mutex_ );
        const auto record = std::find_if(
            records_.begin(),
            records_.end(),
            [id]( const Record& candidate )
            {
                return candidate.station.id == id;
            } );
        if ( record == records_.end() )
        {
            return false;
        }
        records_.erase( record );

        return true;
    }

    std::vector<Station> StationList::stations() const
    {
        const std::lock_guard<std::mutex> lock( mutex_ );
        std::vector<Station> stations;
        stations.reserve( records_.size() );
        for ( const Record& record : records_ )
        {
            stations.push_back( record.station );
        }

        return stations;
    }

    std::optional<Station> StationList::find( const std::string_view id ) const
    {
        const std::lock_guard<std::mutex> lock( mutex_ );
        const Record* record = record_in( records_, id );
        if ( record == nullptr )
        {
            return std::nullopt;
        }

        return record->station;
    }

    std::optional<std::string> StationList::token_of( const std::string_view id ) const
    {
        const std::lock_guard<std::mutex> lock( mutex_ );
        const Record* record = record_in( records_, id );
        if ( record == nullptr || record->station.state == domain::StationState::stopping )
        {
            return std::nullopt;
        }

        return record->token;
    }

    StopOutcome StationList::begin_stop( const std::string_view id )
    {
        StopOutcome outcome;

        const std::lock_guard<std::mutex> lock( mutex_ );
        Record* record = record_in( records_, id );
        if ( record == nullptr )
        {
            outcome.result = StopResult::not_found;
            return outcome;
        }

        Station& station = record->station;
        if ( station.state == domain::StationState::stopping )
        {
            outcome.result = StopResult::busy;
            return outcome;
        }

        outcome.result = StopResult::stopping;
        outcome.change = StateChange{ station.id, station.state, domain::StationState::stopping };
        record->events.add( log_event(
            clock_.now(),
            domain::LogEventKind::stop_requested,
            station.id,
            station.state,
            domain::StationState::stopping ) );
        station.state = domain::StationState::stopping;
        outcome.station = station;

        return outcome;
    }

    std::vector<StateChange> StationList::begin_stop_all()
    {
        const TimePoint now = clock_.now();
        std::vector<StateChange> changes;

        const std::lock_guard<std::mutex> lock( mutex_ );
        for ( Record& record : records_ )
        {
            Station& station = record.station;
            if ( station.state != domain::StationState::stopping )
            {
                changes.push_back( StateChange{ station.id, station.state, domain::StationState::stopping } );
                record.events.add( log_event(
                    now,
                    domain::LogEventKind::stop_requested,
                    station.id,
                    station.state,
                    domain::StationState::stopping ) );
                station.state = domain::StationState::stopping;
            }
        }

        return changes;
    }

    std::optional<EventOutcome>
    StationList::apply( const std::string_view station_id, const domain::StationEvent& event )
    {
        EventOutcome outcome;
        outcome.time = clock_.now();
        const bool is_boot = std::holds_alternative<domain::StationBooted>( event );

        const std::lock_guard<std::mutex> lock( mutex_ );
        Record* record = record_in( records_, station_id );
        if ( record == nullptr )
        {
            return std::nullopt;
        }

        Station& station = record->station;
        record->last_message_at = outcome.time;
        if ( is_boot )
        {
            outcome.boot_accepted = domain::accepts_boot( station.state );
        }
        else if ( std::holds_alternative<domain::StationHeartbeat>( event ) )
        {
            station.last_heartbeat_at = outcome.time;
        }

        const domain::StationState next = domain::state_after_message( station.state, is_boot );
        if ( is_boot )
        {
            // A boot is written even when it changes nothing, so the log
            // shows a boot the service refused too.
            record->events.add(
                log_event( outcome.time, domain::LogEventKind::boot_notification, station.id, station.state, next ) );
        }
        else if ( next != station.state )
        {
            record->events.add(
                log_event( outcome.time, domain::LogEventKind::state_changed, station.id, station.state, next ) );
        }
        if ( next != station.state )
        {
            outcome.change = StateChange{ station.id, station.state, next };
            station.state = next;
        }

        if ( const auto* change = std::get_if<domain::ConnectorStateChanged>( &event ) )
        {
            const std::optional<domain::ConnectorState> before = connector_state_of( station.connectors, *change );
            outcome.unknown_connector = !apply_connector_state( station.connectors, *change );
            if ( before && *before != change->state )
            {
                record->events.add( log_event(
                    outcome.time,
                    domain::LogEventKind::connector_changed,
                    station.id,
                    *before,
                    change->state,
                    change->connector_id ) );
            }
        }

        return outcome;
    }

    std::vector<StateChange> StationList::check_timeouts()
    {
        const TimePoint now = clock_.now();
        std::vector<StateChange> changes;

        const std::lock_guard<std::mutex> lock( mutex_ );
        for ( Record& record : records_ )
        {
            Station& station = record.station;
            const TimePoint last_message_at = record.last_message_at.value_or( station.created_at );
            const domain::StationState next =
                domain::state_after_waiting( station.state, now - station.created_at, now - last_message_at );
            if ( next != station.state )
            {
                changes.push_back( StateChange{ station.id, station.state, next } );
                record.events.add( log_event( now, timeout_kind( next ), station.id, station.state, next ) );
                station.state = next;
            }
        }

        return changes;
    }

    std::optional<std::vector<domain::StationLogEvent>> StationList::events_of( const std::string_view id ) const
    {
        const std::lock_guard<std::mutex> lock( mutex_ );
        const Record* record = record_in( records_, id );
        if ( record == nullptr )
        {
            return std::nullopt;
        }

        return record->events.newest_first();
    }
}  // namespace ev_charging::application
