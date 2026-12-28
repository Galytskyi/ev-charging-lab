#include "domain/station_log_event.h"

namespace ev_charging::domain
{
    std::string_view log_event_kind_name( const LogEventKind kind )
    {
        switch ( kind )
        {
            case LogEventKind::started:
                return "started";
            case LogEventKind::boot_notification:
                return "boot_notification";
            case LogEventKind::state_changed:
                return "state_changed";
            case LogEventKind::heartbeat_lost:
                return "heartbeat_lost";
            case LogEventKind::boot_timeout:
                return "boot_timeout";
            case LogEventKind::connector_changed:
                return "connector_changed";
            case LogEventKind::stop_requested:
                return "stop_requested";
        }

        return "unknown";
    }

    std::string_view logged_state_name( const LoggedState& state )
    {
        if ( const auto* station_state = std::get_if<StationState>( &state ) )
        {
            return station_state_name( *station_state );
        }

        return connector_state_name( std::get<ConnectorState>( state ) );
    }
}  // namespace ev_charging::domain
