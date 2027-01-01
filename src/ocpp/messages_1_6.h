#pragma once

// The messages of OCPP 1.6J that a station and the service exchange from
// the start of the connection: each request and its response, with the
// rules of OCPP 1.6 for their fields.
//
//   Station                                        Service
//      BootNotification   {chargePointVendor, chargePointModel ...}  -->
//                     <--  {status, currentTime, interval}
//      StatusNotification {connectorId, errorCode, status ...}       -->
//                     <--  {}
//      Heartbeat          {}  every interval seconds                  -->
//                     <--  {currentTime}
//
// A read_ function reads the payload of a frame and throws OcppError with
// the code of the rule that the payload breaks. A write_ function writes
// the payload and checks it with the same rules, so a side never sends
// what the other side refuses. Limits of text count characters.
//

#include "ocpp/utc_time.h"

#include <cstddef>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>

namespace ev_charging::ocpp::v16
{
    // The actions of the messages, as a CALL names them.
    //
    constexpr std::string_view boot_notification_action = "BootNotification";
    constexpr std::string_view heartbeat_action = "Heartbeat";
    constexpr std::string_view status_notification_action = "StatusNotification";

    // The first message of a station on a new connection: who made it.
    // The limits are the string types of OCPP 1.6 (CiString20Type ...).
    // Every field has an initializer, so a request may be written with its
    // first fields only: the rest stay empty, and GCC does not warn about
    // them (-Wmissing-field-initializers).
    //
    struct BootNotificationRequest
    {
        std::string charge_point_vendor{};                        // chargePointVendor, up to 20 characters
        std::string charge_point_model{};                         // chargePointModel, up to 20 characters
        std::optional<std::string> charge_point_serial_number{};  // chargePointSerialNumber, up to 25
        std::optional<std::string> charge_box_serial_number{};    // chargeBoxSerialNumber, up to 25
        std::optional<std::string> firmware_version{};            // firmwareVersion, up to 50
        std::optional<std::string> iccid{};                       // iccid of the modem, up to 20
        std::optional<std::string> imsi{};                        // imsi of the modem, up to 20
        std::optional<std::string> meter_type{};                  // meterType, up to 25
        std::optional<std::string> meter_serial_number{};         // meterSerialNumber, up to 25
    };

    // Whether the service lets the station in.
    //
    enum class RegistrationStatus
    {
        accepted,  // Accepted: the station may send other messages
        pending,   // Pending: the station asks again after interval seconds
        rejected   // Rejected: the station asks again after interval seconds
    };

    // The answer of the service to BootNotification.
    //
    struct BootNotificationResponse
    {
        RegistrationStatus status = RegistrationStatus::accepted;  // status
        UtcTime current_time;                                      // currentTime, the time of the service
        int interval_seconds = 0;                                  // interval: heartbeat or retry, 0 or more
    };

    // A heartbeat: its payload is empty.
    //
    struct HeartbeatRequest
    {
    };

    // The answer of the service to a heartbeat.
    //
    struct HeartbeatResponse
    {
        UtcTime current_time;  // currentTime, the time of the service
    };

    // The state of a connector, ChargePointStatus of OCPP 1.6.
    //
    enum class ChargePointStatus
    {
        available,       // Available
        preparing,       // Preparing: a car is plugged in or a driver is identified
        charging,        // Charging
        suspended_evse,  // SuspendedEVSE: the station does not give energy
        suspended_ev,    // SuspendedEV: the car does not take energy
        finishing,       // Finishing: the session ended, the car is still plugged in
        reserved,        // Reserved
        unavailable,     // Unavailable
        faulted          // Faulted
    };

    // The error of a connector, ChargePointErrorCode of OCPP 1.6.
    //
    enum class ChargePointErrorCode
    {
        connector_lock_failure,  // ConnectorLockFailure
        ev_communication_error,  // EVCommunicationError
        ground_failure,          // GroundFailure
        high_temperature,        // HighTemperature
        internal_error,          // InternalError
        local_list_conflict,     // LocalListConflict
        no_error,                // NoError
        other_error,             // OtherError
        over_current_failure,    // OverCurrentFailure
        over_voltage,            // OverVoltage
        power_meter_failure,     // PowerMeterFailure
        power_switch_failure,    // PowerSwitchFailure
        reader_failure,          // ReaderFailure
        reset_failure,           // ResetFailure
        under_voltage,           // UnderVoltage
        weak_signal              // WeakSignal
    };

    // A connector, or with connectorId 0 the whole station, changed its
    // state.
    //
    struct StatusNotificationRequest
    {
        int connector_id = 0;  // connectorId: 0 the station, 1, 2 ... a connector
        ChargePointErrorCode error_code = ChargePointErrorCode::no_error;  // errorCode
        ChargePointStatus status = ChargePointStatus::available;           // status
        std::optional<std::string> info;                                   // info, up to 50 characters
        std::optional<UtcTime> timestamp;                                  // timestamp of the change
        std::optional<std::string> vendor_id;                              // vendorId, up to 255 characters
        std::optional<std::string> vendor_error_code;                      // vendorErrorCode, up to 50 characters
    };

    // The answer to StatusNotification: its payload is empty.
    //
    struct StatusNotificationResponse
    {
    };

    BootNotificationRequest read_boot_notification_request( const nlohmann::json& payload );
    nlohmann::json write_boot_notification_request( const BootNotificationRequest& request );

    BootNotificationResponse read_boot_notification_response( const nlohmann::json& payload );
    nlohmann::json write_boot_notification_response( const BootNotificationResponse& response );

    HeartbeatRequest read_heartbeat_request( const nlohmann::json& payload );
    nlohmann::json write_heartbeat_request( const HeartbeatRequest& request );

    HeartbeatResponse read_heartbeat_response( const nlohmann::json& payload );
    nlohmann::json write_heartbeat_response( const HeartbeatResponse& response );

    StatusNotificationRequest read_status_notification_request( const nlohmann::json& payload );
    nlohmann::json write_status_notification_request( const StatusNotificationRequest& request );

    StatusNotificationResponse read_status_notification_response( const nlohmann::json& payload );
    nlohmann::json write_status_notification_response( const StatusNotificationResponse& response );
}  // namespace ev_charging::ocpp::v16
