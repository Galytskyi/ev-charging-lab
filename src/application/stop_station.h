#pragma once

// The use case "stop a station": an administrator asks to stop a station,
// and the service ends its program in the background.
//
//   stop( "st-7f3a" )
//      |  StationList::begin_stop: "stopping" at once; its token is no
//      |  longer accepted, so the service closes its connection, which
//      |  asks the program to end, and the station cannot connect again
//      |  the answer goes back at once: the request does not wait
//      v
//   the thread of the stops, one station after another:
//      IStationRuntime::stop   the program ends by itself within 10 s,
//      |                       or by force after them
//      v
//   StationList::remove   the station leaves the list, and only now its
//                         place under the limit of stations is free
//
// The station leaves the list also when the runtime fails to end its
// program: what failed goes to the report, for the log, which names what
// is left to clean up by hand. Otherwise the station would stay
// "stopping" for ever and keep its place under the limit.
//
// One thread is enough: a station that ends by itself takes well under a
// second, and only a station that does not end keeps the thread for its
// 10 s.
//
// The same thread also ends a program that has no station to stop any
// more: the start of a station whose stop came while its program was
// starting hands its program over with stop_program, so the request of
// the start does not wait for the program to end.
//

#include "application/station_list.h"
#include "application/station_runtime.h"

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace ev_charging::application
{
    // A station whose stop is over: it has left the list.
    //
    struct StationStopped
    {
        std::string station_id;
        std::string failure;  // Empty when the program ended; otherwise what the runtime said, for the log alone
    };

    // Gets every station whose stop is over, and every program of
    // stop_program that could not be ended, on the thread of the stops.
    // It must not throw.
    //
    using StopReport = std::function<void( const StationStopped& stopped )>;

    // Stops stations in the background: the request makes the station
    // "stopping" and returns, a thread of its own ends the program and
    // takes the station out of the list. It may be called from several
    // threads at once.
    //
    class StationStopper
    {
    public:
        // Starts the thread of the stops with the list of stations, the
        // runtime that ends their programs, and the report of each stop
        // that is over. The list and the runtime must outlive it.
        //
        StationStopper( StationList& stations, IStationRuntime& runtime, StopReport report );

        // Finishes every stop asked for before, then ends the thread.
        //
        ~StationStopper();

        StationStopper( const StationStopper& ) = delete;
        StationStopper& operator=( const StationStopper& ) = delete;

        // Stops the station with the id: "stopping" at once, as the
        // diagram above shows, and the rest on the thread of the stops.
        // Gives not_found or busy, and changes nothing, when no station
        // has the id or it is "stopping" already.
        //
        StopOutcome stop( std::string_view id );

        // Stops every station of the list that is not "stopping" yet, as
        // stop does, and gives the change of each, for the log. The
        // service does it when it ends.
        //
        std::vector<StateChange> stop_all();

        // Ends the program of the station with the id on the thread of
        // the stops, after the stops asked for before, and returns at
        // once. The list is not changed, and only a failure is reported:
        // the station has left the list, or is leaving it through a stop
        // of its own. A program that has ended already is left alone, as
        // the runtime does.
        //
        void stop_program( std::string_view id );

        // Waits until every stop asked for so far is over.
        //
        void wait_until_done();

    private:
        // The loop of the thread of the stops.
        //
        void run();

        // One stop the thread has to make.
        //
        struct Job
        {
            std::string station_id;
            bool program_only = false;  // True for stop_program: the list is left as it is
        };

        // Ends the program of one station and, unless the job is for the
        // program alone, takes the station out of the list.
        //
        void stop_now( const Job& job );

        StationList& stations_;
        IStationRuntime& runtime_;
        StopReport report_;
        std::mutex mutex_;                 // Guards waiting_, busy_ and closing_
        std::condition_variable changed_;  // Wakes the thread and wait_until_done
        std::deque<Job> waiting_;          // The stops to make, in the order asked
        bool busy_ = false;                // True while the thread stops a station
        bool closing_ = false;             // True when the destructor asks the thread to end
        std::thread thread_;               // Started last, once every other member is ready
    };
}  // namespace ev_charging::application
