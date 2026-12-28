#pragma once

// The state of a station as the service sees it, and the rules that change
// it. The service learns that a station is alive only from the station
// itself, from the messages on its connection, so the state follows the
// messages and the silence between them:
//
//   starting --- boot accepted ---> online --- silent 3 x interval ---> offline
//      |                              ^                                    |
//      |                              +-------- a message again -----------+
//      +--- no boot within 30 s ---> failed
//
//   any state but stopping --- an administrator stops it ---> stopping
//   stopping --- its program has ended ---> leaves the list
//
// A station starts in "starting" when the service puts it in its list.
// "failed" is final: the service gave up on the station and refuses its
// boot from then on. "stopping" is final too: the service ends the
// program of the station, and the station leaves the list once it has. A closed connection alone changes nothing: the
// station may connect again at once, and only its silence makes it
// "offline".
//
// The rules take the time that passed as values; they never read a clock,
// so the tests give them any time they need.
//

#include <chrono>
#include <string_view>

namespace ev_charging::domain
{
    // The state of a station.
    //
    enum class StationState
    {
        starting,  // In the list of the service; no boot of the station accepted yet
        online,    // The boot was accepted and the station keeps talking
        offline,   // No message of any kind for silence_timeout; the station may still run
        failed,    // No boot accepted within boot_timeout; final
        stopping   // The service ends the program of the station; final until the station leaves the list
    };

    // How long a new station has to boot: a station that has no boot
    // accepted this long after the service put it in its list is
    // "failed". A station program connects and boots within a second or
    // two; 30 s leaves room for a slow start of a container.
    //
    constexpr std::chrono::seconds boot_timeout{ 30 };

    // How often a station sends a heartbeat: the interval the service
    // gives a station in the answer to its boot. 10 s keeps the state on
    // the page fresh and the log short.
    //
    constexpr std::chrono::seconds heartbeat_interval{ 10 };

    // How many heartbeats in a row a station may miss before it is
    // "offline": one lost or late heartbeat is not yet a reason.
    //
    constexpr int missed_heartbeats_before_offline = 3;

    // How long an online station may be silent: 3 x 10 s = 30 s.
    //
    constexpr std::chrono::seconds silence_timeout = heartbeat_interval * missed_heartbeats_before_offline;

    // The word of a state, as the API and the log write it: "starting",
    // "online", "offline", "failed", "stopping".
    //
    std::string_view station_state_name( StationState state );

    // True when the service accepts a boot of a station in this state:
    // in every state but "failed" and "stopping".
    //
    bool accepts_boot( StationState state );

    // The state after a message of the station: is_boot is true for a
    // boot, which the service accepts as accepts_boot says, and false for
    // any other message.
    //
    //   starting   a boot makes it online; another message changes nothing
    //   online     stays online
    //   offline    any message makes it online again
    //   failed     stays failed
    //   stopping   stays stopping
    //
    StationState state_after_message( StationState state, bool is_boot );

    // The state after a time without the messages that keep the station
    // in its state. since_start is the time since the service put the
    // station in its list; since_last_message the time since the last
    // message of the station, of any kind.
    //
    //   starting   since_start of boot_timeout or more makes it failed
    //   online     since_last_message of silence_timeout or more makes it offline
    //   offline    stays offline
    //   failed     stays failed
    //   stopping   stays stopping
    //
    StationState state_after_waiting(
        StationState state,
        std::chrono::nanoseconds since_start,
        std::chrono::nanoseconds since_last_message );
}  // namespace ev_charging::domain
