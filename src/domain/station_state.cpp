#include "domain/station_state.h"

namespace ev_charging::domain
{
    std::string_view station_state_name( const StationState state )
    {
        switch ( state )
        {
            case StationState::starting:
                return "starting";
            case StationState::online:
                return "online";
            case StationState::offline:
                return "offline";
            case StationState::failed:
                return "failed";
            case StationState::stopping:
                return "stopping";
        }

        return "unknown";
    }

    bool accepts_boot( const StationState state )
    {
        return state != StationState::failed && state != StationState::stopping;
    }

    StationState state_after_message( const StationState state, const bool is_boot )
    {
        switch ( state )
        {
            case StationState::starting:
                return is_boot ? StationState::online : StationState::starting;
            case StationState::online:
            case StationState::offline:
                return StationState::online;
            case StationState::failed:
            case StationState::stopping:
                return state;
        }

        return state;
    }

    StationState state_after_waiting(
        const StationState state,
        const std::chrono::nanoseconds since_start,
        const std::chrono::nanoseconds since_last_message )
    {
        if ( state == StationState::starting && since_start >= boot_timeout )
        {
            return StationState::failed;
        }

        if ( state == StationState::online && since_last_message >= silence_timeout )
        {
            return StationState::offline;
        }

        return state;
    }
}  // namespace ev_charging::domain
