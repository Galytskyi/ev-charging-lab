#include "ocpp/protocol_1_6.h"

#include "ocpp/messages_1_6.h"

#include <array>
#include <utility>

namespace ev_charging::ocpp
{
    namespace
    {
        using domain::ConnectorError;
        using domain::ConnectorState;
        using v16::ChargePointErrorCode;
        using v16::ChargePointStatus;

        // The name of the subprotocol of OCPP 1.6J.
        //
        constexpr std::string_view subprotocol_name = "ocpp1.6";

        // Every state of a connector of OCPP 1.6 with the state of the
        // domain; the two lists have the same states.
        //
        constexpr std::array<std::pair<ChargePointStatus, ConnectorState>, 9> states = { {
            { ChargePointStatus::available, ConnectorState::available },
            { ChargePointStatus::preparing, ConnectorState::preparing },
            { ChargePointStatus::charging, ConnectorState::charging },
            { ChargePointStatus::suspended_ev, ConnectorState::suspended_by_car },
            { ChargePointStatus::suspended_evse, ConnectorState::suspended_by_station },
            { ChargePointStatus::finishing, ConnectorState::finishing },
            { ChargePointStatus::reserved, ConnectorState::reserved },
            { ChargePointStatus::unavailable, ConnectorState::unavailable },
            { ChargePointStatus::faulted, ConnectorState::faulted },
        } };

        // Every error of a connector of OCPP 1.6 with the error of the
        // domain.
        //
        constexpr std::array<std::pair<ChargePointErrorCode, ConnectorError>, 16> errors = { {
            { ChargePointErrorCode::no_error, ConnectorError::none },
            { ChargePointErrorCode::connector_lock_failure, ConnectorError::connector_lock },
            { ChargePointErrorCode::ev_communication_error, ConnectorError::car_communication },
            { ChargePointErrorCode::ground_failure, ConnectorError::ground_failure },
            { ChargePointErrorCode::high_temperature, ConnectorError::high_temperature },
            { ChargePointErrorCode::internal_error, ConnectorError::internal },
            { ChargePointErrorCode::local_list_conflict, ConnectorError::local_list_conflict },
            { ChargePointErrorCode::other_error, ConnectorError::other },
            { ChargePointErrorCode::over_current_failure, ConnectorError::over_current },
            { ChargePointErrorCode::over_voltage, ConnectorError::over_voltage },
            { ChargePointErrorCode::power_meter_failure, ConnectorError::power_meter },
            { ChargePointErrorCode::power_switch_failure, ConnectorError::power_switch },
            { ChargePointErrorCode::reader_failure, ConnectorError::card_reader },
            { ChargePointErrorCode::reset_failure, ConnectorError::reset },
            { ChargePointErrorCode::under_voltage, ConnectorError::under_voltage },
            { ChargePointErrorCode::weak_signal, ConnectorError::weak_signal },
        } };

        // The other value of the pair of a list that holds a value: the
        // second for a first and the first for a second. Every value is
        // in its list.
        //
        template <typename To, typename From, std::size_t size>
        To second_for( const std::array<std::pair<From, To>, size>& pairs, const From value )
        {
            for ( const auto& [from, to] : pairs )
            {
                if ( from == value )
                {
                    return to;
                }
            }

            return pairs.front().second;
        }

        template <typename From, typename To, std::size_t size>
        From first_for( const std::array<std::pair<From, To>, size>& pairs, const To value )
        {
            for ( const auto& [from, to] : pairs )
            {
                if ( to == value )
                {
                    return from;
                }
            }

            return pairs.front().first;
        }

        // The event of the payload of a CALL, by its action. An action
        // that is none of the three messages is NotImplemented.
        //
        domain::StationEvent read_event( const Call& call )
        {
            if ( call.action == v16::boot_notification_action )
            {
                const v16::BootNotificationRequest request = v16::read_boot_notification_request( call.payload );

                return domain::StationBooted{
                    request.charge_point_vendor,
                    request.charge_point_model,
                    request.charge_point_serial_number,
                    request.firmware_version,
                };
            }
            if ( call.action == v16::heartbeat_action )
            {
                v16::read_heartbeat_request( call.payload );

                return domain::StationHeartbeat{};
            }
            if ( call.action == v16::status_notification_action )
            {
                const v16::StatusNotificationRequest request = v16::read_status_notification_request( call.payload );

                return domain::ConnectorStateChanged{
                    request.connector_id,
                    second_for( states, request.status ),
                    second_for( errors, request.error_code ),
                    request.info,
                };
            }

            throw OcppError( ErrorCode::not_implemented, "the action " + call.action + " is not known" );
        }

        // The action and the payload of the CALL of an event.
        //
        Call call_of( const std::string& message_id, const domain::StationEvent& event )
        {
            if ( const auto* booted = std::get_if<domain::StationBooted>( &event ) )
            {
                v16::BootNotificationRequest request;
                request.charge_point_vendor = booted->vendor;
                request.charge_point_model = booted->model;
                request.charge_point_serial_number = booted->serial_number;
                request.firmware_version = booted->firmware_version;

                return Call{
                    message_id,
                    std::string( v16::boot_notification_action ),
                    v16::write_boot_notification_request( request ) };
            }
            if ( std::holds_alternative<domain::StationHeartbeat>( event ) )
            {
                return Call{ message_id, std::string( v16::heartbeat_action ), v16::write_heartbeat_request( {} ) };
            }

            const auto& changed = std::get<domain::ConnectorStateChanged>( event );
            v16::StatusNotificationRequest request;
            request.connector_id = changed.connector_id;
            request.status = first_for( states, changed.state );
            request.error_code = first_for( errors, changed.error );
            request.info = changed.info;

            return Call{
                message_id,
                std::string( v16::status_notification_action ),
                v16::write_status_notification_request( request ) };
        }

        // The payload of the CALLRESULT that answers an event.
        //
        nlohmann::json answer_payload( const domain::StationEvent& event, const ServiceAnswer& answer )
        {
            if ( std::holds_alternative<domain::StationBooted>( event ) )
            {
                constexpr std::array<std::pair<BootAnswer, v16::RegistrationStatus>, 3> boot_answers = { {
                    { BootAnswer::accepted, v16::RegistrationStatus::accepted },
                    { BootAnswer::pending, v16::RegistrationStatus::pending },
                    { BootAnswer::rejected, v16::RegistrationStatus::rejected },
                } };

                return v16::write_boot_notification_response(
                    { second_for( boot_answers, answer.boot ),
                      answer.current_time,
                      answer.heartbeat_interval_seconds } );
            }
            if ( std::holds_alternative<domain::StationHeartbeat>( event ) )
            {
                return v16::write_heartbeat_response( { answer.current_time } );
            }

            return v16::write_status_notification_response( {} );
        }

        // Writes a frame and reads it back, so a message id that breaks a
        // rule of the frame is refused before it is sent.
        //
        std::string write_checked( const Frame& frame )
        {
            std::string text = write_frame( frame );
            read_frame( text );

            return text;
        }
    }  // namespace

    std::string_view Ocpp16Protocol::subprotocol() const
    {
        return subprotocol_name;
    }

    IncomingFrame Ocpp16Protocol::read_station_frame( const std::string_view text ) const
    {
        std::string message_id;
        try
        {
            const Frame frame = read_frame( text );
            const auto* call = std::get_if<Call>( &frame );
            if ( call == nullptr )
            {
                return AnswerFrame{ std::visit(
                    []( const auto& kind )
                    {
                        return kind.message_id;
                    },
                    frame ) };
            }
            message_id = call->message_id;

            return EventCall{ message_id, read_event( *call ) };
        }
        catch ( const OcppError& error )
        {
            if ( error.message_type() == MessageType::call_result || error.message_type() == MessageType::call_error )
            {
                return BrokenAnswerFrame{ error.message_id(), error.code(), error.what() };
            }

            // The payload does not know the message id; the frame does.
            const OcppError with_id(
                error.code(), error.what(), error.message_id().empty() ? message_id : error.message_id() );

            return RefusedFrame{ with_id.code(), with_id.what(), write_frame( call_error_for( with_id ) ) };
        }
    }

    std::string Ocpp16Protocol::write_event( const std::string& message_id, const domain::StationEvent& event ) const
    {
        return write_checked( call_of( message_id, event ) );
    }

    std::string Ocpp16Protocol::write_answer(
        const std::string& message_id,
        const domain::StationEvent& event,
        const ServiceAnswer& answer ) const
    {
        return write_checked( CallResult{ message_id, answer_payload( event, answer ) } );
    }
}  // namespace ev_charging::ocpp
