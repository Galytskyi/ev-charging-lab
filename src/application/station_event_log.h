#pragma once

// The event log of one station: its last events, in memory. A new event
// goes in at the newest end; once the log is full, the oldest event gives
// way to it, so the log never grows past its capacity:
//
//   capacity 3:  add a, b, c   ->  c b a
//                add d         ->  d c b      (a gives way)
//
// The log has no lock of its own: the list of stations keeps one log in
// the record of each station and guards it with the mutex of the list, so
// an event and the change it tells of are written under one lock, and
// the log goes with the station when the station leaves the list.
//

#include "domain/station_log_event.h"

#include <cstddef>
#include <deque>
#include <vector>

namespace ev_charging::application
{
    // How many events the log of a station keeps. A station that is
    // started, boots and reports two connectors writes about five events;
    // one that keeps losing its connection writes two at each loss. 200
    // covers the history of a working day of such a station on the screen
    // of the operator, and 200 events of a few hundred stations stay a
    // few megabytes of memory.
    //
    constexpr std::size_t events_per_station = 200;

    // The last events of one station.
    //
    class StationEventLog
    {
    public:
        // Makes an empty log that keeps at most capacity events; a test
        // gives a small one.
        //
        explicit StationEventLog( std::size_t capacity = events_per_station );

        // Adds the event at the newest end; the oldest event leaves a full
        // log first.
        //
        void add( domain::StationLogEvent event );

        // Every event of the log, the newest first.
        //
        std::vector<domain::StationLogEvent> newest_first() const;

    private:
        std::size_t capacity_;
        std::deque<domain::StationLogEvent> events_;  // The oldest at the front, the newest at the back
    };
}  // namespace ev_charging::application
