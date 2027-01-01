#pragma once

// The station runtime of Linux: each station is a container of the image
// of the station program, ev-charging-station, started through the container
// command, podman or docker, which works the same with both.
//
//   start( station )
//     |  once:  <command> network inspect --format {{.Name}} evc-stations
//     |         and, when it is not there,
//     |         <command> network create --label ev-charging=1 evc-stations
//     |  <command> run -d --pull never --name evc-<id> --label ev-charging=1
//     |            --network evc-stations
//     |            --add-host host.containers.internal:host-gateway
//     |            --memory 64m --cpus 0.5
//     |            -e EVC_STATION_ID -e EVC_SERVICE_URL
//     |            -e EVC_STATION_TOKEN -e EVC_STATION_PROFILE <image>
//     v
//   the container evc-<id>, which the command leaves running
//
//   stop( station id )   <command> stop -t 10 evc-<id>, then rm evc-<id>
//
// Every argument comes from the settings of the service or from the id the
// service made; nothing a client sent becomes an argument, so nothing of a
// request can become an option of the container. "-e NAME" without a value
// tells the command to take the value from its own environment: the
// values, the token of the station among them, are in the environment of
// the command alone, because the arguments of a process are seen by every
// user of the computer. No setting of the service (no EVC_ variable, the
// administrator token among them) reaches the command; its other variables
// do, since the command finds its own settings there (HOME,
// XDG_RUNTIME_DIR, DOCKER_HOST and the like).
//
// "--pull never" keeps the command from fetching an image of the same name
// from a registry: the image is built on the host itself.
//
// The output and the errors of the command for a station go to
// <log folder>/<id>.log; the output of the station itself is in the
// container (<command> logs evc-<id>).
//

#include "application/station_runtime.h"
#include "infrastructure/command.h"

#include <filesystem>
#include <functional>
#include <mutex>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace ev_charging::infrastructure
{
    // Gives the URL a station connects to by its id, for example
    // "ws://host.containers.internal:8080/stations/st-7f3a/connection".
    //
    using ContainerStationUrl = std::function<std::string( const std::string& station_id )>;

    // The name of the container network of the stations, and the label
    // every container and network of the project carries.
    //
    constexpr std::string_view station_network = "evc-stations";
    constexpr std::string_view project_label = "ev-charging=1";

    // The name a station container reaches the host of the service by.
    // Podman gives every container this name by itself, docker does not,
    // so the runtime names it in every run, with --add-host, for the
    // address "host-gateway" of the host: the same name then works with
    // both.
    //
    constexpr std::string_view container_host_name = "host.containers.internal";

    // The name of the container of a station: "evc-st-7f3a".
    //
    std::string station_container_name( std::string_view station_id );

    class ContainerStationRuntime final : public application::IStationRuntime
    {
    public:
        // Makes the runtime with the container command split into its
        // words, for example { "podman" } or { "sudo", "-n", "podman" },
        // the image of the stations, the URL of the service for each
        // station, and the folder of the output of the command, which is
        // made at the first start. Nothing is run yet.
        //
        ContainerStationRuntime(
            std::vector<std::string> command,
            std::string image,
            ContainerStationUrl station_url,
            std::filesystem::path log_folder );

        // Stops and removes every container the runtime started and has
        // not stopped.
        //
        ~ContainerStationRuntime() override;

        ContainerStationRuntime( const ContainerStationRuntime& ) = delete;
        ContainerStationRuntime& operator=( const ContainerStationRuntime& ) = delete;

        // Makes the network of the stations when it is not there yet, and
        // starts the container of the station. Throws
        // application::StationRuntimeError when the command cannot be run
        // or ends with an error; the message names the file of its output.
        //
        void start( const application::StationToStart& station ) override;

        // Stops the container of the station, waiting at most 10 seconds
        // before it is killed, and removes it. Other starts and stops go
        // on meanwhile. Throws
        // application::StationRuntimeError when it cannot be removed.
        //
        void stop( std::string_view station_id ) override;

    private:
        // Runs the container command with the arguments after its words,
        // with the output going to the file, and gives its exit code.
        // Throws application::StationRuntimeError when it cannot be run.
        //
        int
        run( const std::vector<std::string>& arguments,
             const EnvironmentVariables& station_variables,
             const std::filesystem::path& output_file ) const;

        // Makes the network of the stations when this runtime has not seen
        // it yet. The caller holds network_mutex_.
        //
        void make_network( const std::filesystem::path& output_file );

        // Stops and removes the container of one station. Throws
        // application::StationRuntimeError when it cannot be removed.
        //
        void remove_container( const std::string& station_id ) const;

        // The file of the output of the command for a station.
        //
        std::filesystem::path log_file( const std::string& station_id ) const;

        std::vector<std::string> command_;
        std::string image_;
        ContainerStationUrl station_url_;
        std::filesystem::path log_folder_;
        EnvironmentVariables command_environment_;       // The variables of the service the command gets
        std::mutex network_mutex_;                       // Guards network_ready_
        bool network_ready_ = false;                     // True once the network of the stations is there
        std::mutex mutex_;                               // Guards containers_
        std::set<std::string, std::less<>> containers_;  // The ids of the stations whose containers run
    };
}  // namespace ev_charging::infrastructure
