#include "domain/station_events.h"

namespace ev_charging::domain
{
    std::string_view connector_state_name( const ConnectorState state )
    {
        switch ( state )
        {
            case ConnectorState::available:
                return "available";
            case ConnectorState::preparing:
                return "preparing";
            case ConnectorState::charging:
                return "charging";
            case ConnectorState::suspended_by_car:
                return "suspended_by_car";
            case ConnectorState::suspended_by_station:
                return "suspended_by_station";
            case ConnectorState::finishing:
                return "finishing";
            case ConnectorState::reserved:
                return "reserved";
            case ConnectorState::unavailable:
                return "unavailable";
            case ConnectorState::faulted:
                return "faulted";
        }

        return "unknown";
    }
}  // namespace ev_charging::domain
