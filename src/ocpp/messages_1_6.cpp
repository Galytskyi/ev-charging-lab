#include "ocpp/messages_1_6.h"

#include "ocpp/payload.h"

namespace ev_charging::ocpp::v16
{
    namespace
    {
        // The string types of OCPP 1.6: CiString20Type and the others, by
        // their longest length in characters.
        //
        constexpr std::size_t ci_string_20 = 20;
        constexpr std::size_t ci_string_25 = 25;
        constexpr std::size_t ci_string_50 = 50;
        constexpr std::size_t ci_string_255 = 255;

        // The smallest connectorId: 0 is the station as a whole.
        //
        constexpr int whole_station_connector_id = 0;

        // The smallest interval of BootNotification: 0 lets the station
        // choose how long to wait.
        //
        constexpr int shortest_interval_seconds = 0;

        constexpr ValueNames<RegistrationStatus, 3> registration_status_names = { {
            { RegistrationStatus::accepted, "Accepted" },
            { RegistrationStatus::pending, "Pending" },
            { RegistrationStatus::rejected, "Rejected" },
        } };

        constexpr ValueNames<ChargePointStatus, 9> charge_point_status_names = { {
            { ChargePointStatus::available, "Available" },
            { ChargePointStatus::preparing, "Preparing" },
            { ChargePointStatus::charging, "Charging" },
            { ChargePointStatus::suspended_evse, "SuspendedEVSE" },
            { ChargePointStatus::suspended_ev, "SuspendedEV" },
            { ChargePointStatus::finishing, "Finishing" },
            { ChargePointStatus::reserved, "Reserved" },
            { ChargePointStatus::unavailable, "Unavailable" },
            { ChargePointStatus::faulted, "Faulted" },
        } };

        constexpr ValueNames<ChargePointErrorCode, 16> charge_point_error_code_names = { {
            { ChargePointErrorCode::connector_lock_failure, "ConnectorLockFailure" },
            { ChargePointErrorCode::ev_communication_error, "EVCommunicationError" },
            { ChargePointErrorCode::ground_failure, "GroundFailure" },
            { ChargePointErrorCode::high_temperature, "HighTemperature" },
            { ChargePointErrorCode::internal_error, "InternalError" },
            { ChargePointErrorCode::local_list_conflict, "LocalListConflict" },
            { ChargePointErrorCode::no_error, "NoError" },
            { ChargePointErrorCode::other_error, "OtherError" },
            { ChargePointErrorCode::over_current_failure, "OverCurrentFailure" },
            { ChargePointErrorCode::over_voltage, "OverVoltage" },
            { ChargePointErrorCode::power_meter_failure, "PowerMeterFailure" },
            { ChargePointErrorCode::power_switch_failure, "PowerSwitchFailure" },
            { ChargePointErrorCode::reader_failure, "ReaderFailure" },
            { ChargePointErrorCode::reset_failure, "ResetFailure" },
            { ChargePointErrorCode::under_voltage, "UnderVoltage" },
            { ChargePointErrorCode::weak_signal, "WeakSignal" },
        } };

        // Checks a payload that must be empty, {}: any field in it is a
        // FormationViolation.
        //
        void check_empty_payload( const nlohmann::json& payload )
        {
            PayloadReader( payload, {} );
        }

        // Puts an optional field into a payload when it has a value.
        //
        void put_optional( nlohmann::json& payload, const char* name, const std::optional<std::string>& value )
        {
            if ( value )
            {
                payload[name] = *value;
            }
        }
    }  // namespace

    BootNotificationRequest read_boot_notification_request( const nlohmann::json& payload )
    {
        const PayloadReader reader(
            payload,
            { "chargePointVendor",
              "chargePointModel",
              "chargePointSerialNumber",
              "chargeBoxSerialNumber",
              "firmwareVersion",
              "iccid",
              "imsi",
              "meterType",
              "meterSerialNumber" } );

        return BootNotificationRequest{
            reader.text( "chargePointVendor", ci_string_20 ),
            reader.text( "chargePointModel", ci_string_20 ),
            reader.optional_text( "chargePointSerialNumber", ci_string_25 ),
            reader.optional_text( "chargeBoxSerialNumber", ci_string_25 ),
            reader.optional_text( "firmwareVersion", ci_string_50 ),
            reader.optional_text( "iccid", ci_string_20 ),
            reader.optional_text( "imsi", ci_string_20 ),
            reader.optional_text( "meterType", ci_string_25 ),
            reader.optional_text( "meterSerialNumber", ci_string_25 ),
        };
    }

    nlohmann::json write_boot_notification_request( const BootNotificationRequest& request )
    {
        nlohmann::json payload = {
            { "chargePointVendor", request.charge_point_vendor },
            { "chargePointModel", request.charge_point_model },
        };
        put_optional( payload, "chargePointSerialNumber", request.charge_point_serial_number );
        put_optional( payload, "chargeBoxSerialNumber", request.charge_box_serial_number );
        put_optional( payload, "firmwareVersion", request.firmware_version );
        put_optional( payload, "iccid", request.iccid );
        put_optional( payload, "imsi", request.imsi );
        put_optional( payload, "meterType", request.meter_type );
        put_optional( payload, "meterSerialNumber", request.meter_serial_number );
        read_boot_notification_request( payload );

        return payload;
    }

    BootNotificationResponse read_boot_notification_response( const nlohmann::json& payload )
    {
        const PayloadReader reader( payload, { "status", "currentTime", "interval" } );

        return BootNotificationResponse{
            reader.choice( "status", registration_status_names ),
            reader.time( "currentTime" ),
            reader.whole_number( "interval", shortest_interval_seconds ),
        };
    }

    nlohmann::json write_boot_notification_response( const BootNotificationResponse& response )
    {
        const nlohmann::json payload = {
            { "status", name_of( registration_status_names, response.status ) },
            { "currentTime", write_utc_time( response.current_time ) },
            { "interval", response.interval_seconds },
        };
        read_boot_notification_response( payload );

        return payload;
    }

    HeartbeatRequest read_heartbeat_request( const nlohmann::json& payload )
    {
        check_empty_payload( payload );

        return HeartbeatRequest{};
    }

    nlohmann::json write_heartbeat_request( const HeartbeatRequest& /*request*/ )
    {
        return nlohmann::json::object();
    }

    HeartbeatResponse read_heartbeat_response( const nlohmann::json& payload )
    {
        const PayloadReader reader( payload, { "currentTime" } );

        return HeartbeatResponse{ reader.time( "currentTime" ) };
    }

    nlohmann::json write_heartbeat_response( const HeartbeatResponse& response )
    {
        return { { "currentTime", write_utc_time( response.current_time ) } };
    }

    StatusNotificationRequest read_status_notification_request( const nlohmann::json& payload )
    {
        const PayloadReader reader(
            payload, { "connectorId", "errorCode", "status", "info", "timestamp", "vendorId", "vendorErrorCode" } );

        return StatusNotificationRequest{
            reader.whole_number( "connectorId", whole_station_connector_id ),
            reader.choice( "errorCode", charge_point_error_code_names ),
            reader.choice( "status", charge_point_status_names ),
            reader.optional_text( "info", ci_string_50 ),
            reader.optional_time( "timestamp" ),
            reader.optional_text( "vendorId", ci_string_255 ),
            reader.optional_text( "vendorErrorCode", ci_string_50 ),
        };
    }

    nlohmann::json write_status_notification_request( const StatusNotificationRequest& request )
    {
        nlohmann::json payload = {
            { "connectorId", request.connector_id },
            { "errorCode", name_of( charge_point_error_code_names, request.error_code ) },
            { "status", name_of( charge_point_status_names, request.status ) },
        };
        put_optional( payload, "info", request.info );
        if ( request.timestamp )
        {
            payload["timestamp"] = write_utc_time( *request.timestamp );
        }
        put_optional( payload, "vendorId", request.vendor_id );
        put_optional( payload, "vendorErrorCode", request.vendor_error_code );
        read_status_notification_request( payload );

        return payload;
    }

    StatusNotificationResponse read_status_notification_response( const nlohmann::json& payload )
    {
        check_empty_payload( payload );

        return StatusNotificationResponse{};
    }

    nlohmann::json write_status_notification_response( const StatusNotificationResponse& /*response*/ )
    {
        return nlohmann::json::object();
    }
}  // namespace ev_charging::ocpp::v16
