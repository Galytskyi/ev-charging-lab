#include "application/stop_station.h"

#include <exception>
#include <utility>

namespace ev_charging::application
{
    StationStopper::StationStopper( StationList& stations, IStationRuntime& runtime, StopReport report )
        : stations_( stations ), runtime_( runtime ), report_( std::move( report ) ), thread_(
                                                                                          [this]()
                                                                                          {
                                                                                              run();
                                                                                          } )
    {
    }

    StationStopper::~StationStopper()
    {
        {
            const std::lock_guard<std::mutex> lock( mutex_ );
            closing_ = true;
        }
        changed_.notify_all();
        thread_.join();
    }

    StopOutcome StationStopper::stop( const std::string_view id )
    {
        const StopOutcome outcome = stations_.begin_stop( id );
        if ( outcome.result == StopResult::stopping )
        {
            {
                const std::lock_guard<std::mutex> lock( mutex_ );
                waiting_.push_back( Job{ std::string( id ), false } );
            }
            changed_.notify_all();
        }

        return outcome;
    }

    void StationStopper::stop_program( const std::string_view id )
    {
        {
            const std::lock_guard<std::mutex> lock( mutex_ );
            waiting_.push_back( Job{ std::string( id ), true } );
        }
        changed_.notify_all();
    }

    std::vector<StateChange> StationStopper::stop_all()
    {
        const std::vector<StateChange> changes = stations_.begin_stop_all();
        {
            const std::lock_guard<std::mutex> lock( mutex_ );
            for ( const StateChange& change : changes )
            {
                waiting_.push_back( Job{ change.station_id, false } );
            }
        }
        changed_.notify_all();

        return changes;
    }

    void StationStopper::wait_until_done()
    {
        std::unique_lock<std::mutex> lock( mutex_ );
        changed_.wait(
            lock,
            [this]
            {
                return waiting_.empty() && !busy_;
            } );
    }

    void StationStopper::run()
    {
        std::unique_lock<std::mutex> lock( mutex_ );
        while ( true )
        {
            changed_.wait(
                lock,
                [this]
                {
                    return !waiting_.empty() || closing_;
                } );
            if ( waiting_.empty() )
            {
                return;
            }

            const Job job = std::move( waiting_.front() );
            waiting_.pop_front();
            busy_ = true;
            lock.unlock();

            stop_now( job );

            lock.lock();
            busy_ = false;
            changed_.notify_all();
        }
    }

    void StationStopper::stop_now( const Job& job )
    {
        // Any failure of the runtime is reported, so the thread goes on to
        // the next station.
        StationStopped stopped{ job.station_id, "" };
        try
        {
            runtime_.stop( job.station_id );
        }
        catch ( const std::exception& error )
        {
            stopped.failure = error.what();
            if ( stopped.failure.empty() )
            {
                stopped.failure = "the runtime failed without saying why";
            }
        }

        if ( job.program_only && stopped.failure.empty() )
        {
            return;
        }

        if ( !job.program_only )
        {
            stations_.remove( job.station_id );
        }
        if ( report_ )
        {
            report_( stopped );
        }
    }
}  // namespace ev_charging::application
