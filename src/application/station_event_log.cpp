#include "application/station_event_log.h"

#include <utility>

namespace ev_charging::application
{
    StationEventLog::StationEventLog( const std::size_t capacity ) : capacity_( capacity )
    {
    }

    void StationEventLog::add( domain::StationLogEvent event )
    {
        if ( capacity_ == 0 )
        {
            return;
        }

        if ( events_.size() == capacity_ )
        {
            events_.pop_front();
        }
        events_.push_back( std::move( event ) );
    }

    std::vector<domain::StationLogEvent> StationEventLog::newest_first() const
    {
        return std::vector<domain::StationLogEvent>( events_.rbegin(), events_.rend() );
    }
}  // namespace ev_charging::application
