#pragma once

// The station runtime of Windows: each station is a process of the
// station program, ev-charging-station.exe, started by the service.
//
//   start( station )
//     |  start_command with the path of the program and no argument, never
//     |  through a shell; the settings of the station are its whole
//     |  environment:
//     |    EVC_STATION_ID, EVC_SERVICE_URL, EVC_STATION_TOKEN,
//     |    EVC_STATION_PROFILE, and SystemRoot, PATH, TEMP and TMP of the
//     |    service, which Windows needs to run a program with a network
//     |  its output and its errors go to <log folder>/<id>.log
//     v
//   the process, without a console, in the job object of the runtime
//
//   stop( station id )
//     |  the service has asked the station to end: it closed the
//     |  connection of the station with code 1000, and the program ends
//     |  by itself
//     |  waits up to 10 s for the process to end
//     v
//   the process has not ended: it is ended through its handle
//
// A console program on Windows has no soft stop signal such as SIGTERM,
// and a station process has no console to send Ctrl+Break to, so the
// connection is the way to ask it to end. A process is ended only
// through the handle the runtime got when it started it, never by its
// name or its process id, which another program may have by then.
//
// The job object ends every process in it when its last handle is
// closed, and Windows closes it when the service ends in any way, also by
// force; so no station process outlives the service.
//
// The token of a station goes only into the environment of its process:
// not into its command line, which every user of the computer may read,
// and not into the log. No other variable of the service reaches the
// station, the administrator token included.
//
// On other systems the runtime is built, but every start fails: there the
// stations run as containers.
//

#include "application/station_runtime.h"
#include "infrastructure/command.h"

#include <chrono>
#include <filesystem>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <string_view>

namespace ev_charging::infrastructure
{
    // Gives the URL a station connects to by its id, for example
    // "ws://127.0.0.1:8080/stations/st-7f3a/connection".
    //
    using StationUrl = std::function<std::string( const std::string& station_id )>;

    class ProcessStationRuntime final : public application::IStationRuntime
    {
    public:
        // Makes the runtime with the path of the station program, the URL
        // of the service for each station, and the folder of the output of
        // the stations, which is made at the first start. stop_grace is
        // how long stop waits for a process to end by itself; a test gives
        // a shorter one. Makes the job object; when Windows refuses it,
        // every start fails and says why.
        //
        ProcessStationRuntime(
            std::filesystem::path program,
            StationUrl station_url,
            std::filesystem::path log_folder,
            std::chrono::milliseconds stop_grace = application::stop_grace_period );

        // Ends every process the runtime started and is still running.
        //
        ~ProcessStationRuntime() override;

        ProcessStationRuntime( const ProcessStationRuntime& ) = delete;
        ProcessStationRuntime& operator=( const ProcessStationRuntime& ) = delete;

        // Starts the process of the station and writes its process id and
        // the file of its output to the log. Throws
        // application::StationRuntimeError when the folder of the output,
        // its file or the process cannot be made.
        //
        void start( const application::StationToStart& station ) override;

        // Waits for the process of the station to end by itself, for at
        // most stop_grace, then ends it through its handle; writes which of
        // the two it was to the log. Other starts and stops go on
        // meanwhile.
        //
        void stop( std::string_view station_id ) override;

    private:
        // Ends one process by force and waits a little for it to end.
        //
        void end_process( ChildProcess& process );

        std::filesystem::path program_;
        StationUrl station_url_;
        std::filesystem::path log_folder_;
        std::chrono::milliseconds stop_grace_;  // How long stop waits for a process to end by itself
        void* job_ = nullptr;                   // The handle of the job object; null when it could not be made
        std::string job_failure_;               // Why the job object could not be made
        std::mutex mutex_;                      // Guards processes_
        std::map<std::string, ChildProcess, std::less<>> processes_;  // The process of each station, by id
    };
}  // namespace ev_charging::infrastructure
