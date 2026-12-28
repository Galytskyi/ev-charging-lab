#include "infrastructure/station_messages.h"

#include "ocpp/frame.h"
#include "text/log.h"

#include <nlohmann/json.hpp>
#include <variant>

namespace ev_charging::infrastructure
{
    namespace
    {
        // Writes one frame to the log with its direction.
        //
        void log_frame( const std::string& from, const std::string& to, const std::string_view frame )
        {
            text::write_log( text::LogLevel::info, from + " -> " + to + ": " + std::string( frame ) );
        }

        // The name of the service in the lines of the frames.
        //
        const std::string service_name = "service";
    }  // namespace

    void log_state_change( const application::StateChange& change )
    {
        text::write_log(
            text::LogLevel::info,
            "station " + change.station_id + " is " + std::string( domain::station_state_name( change.to ) ) +
                ", was " + std::string( domain::station_state_name( change.from ) ) );
    }

    StationMessages::StationMessages( const ocpp::IOcppProtocol& protocol, application::StationList& stations )
        : protocol_( protocol ), stations_( stations )
    {
    }

    std::optional<std::string>
    StationMessages::answer( const std::string& station_id, const std::string_view frame ) const
    {
        log_frame( station_id, service_name, frame );

        std::optional<std::string> reply;
        const ocpp::IncomingFrame incoming = protocol_.read_station_frame( frame );
        if ( const auto* call = std::get_if<ocpp::EventCall>( &incoming ) )
        {
            reply = answer_event( station_id, *call );
        }
        else if ( const auto* refused = std::get_if<ocpp::RefusedFrame>( &incoming ) )
        {
            reply = refused->answer;
        }
        else if ( const auto* broken = std::get_if<ocpp::BrokenAnswerFrame>( &incoming ) )
        {
            text::write_log(
                text::LogLevel::error,
                "station " + station_id + " sent an answer that cannot be read, so it is dropped: " +
                    std::string( ocpp::error_code_name( broken->code ) ) + ", " + broken->description );
        }

        if ( reply )
        {
            log_frame( service_name, station_id, *reply );
        }

        return reply;
    }

    std::string StationMessages::answer_event( const std::string& station_id, const ocpp::EventCall& call ) const
    {
        const std::optional<application::EventOutcome> outcome = stations_.apply( station_id, call.event );
        if ( !outcome )
        {
            return ocpp::write_frame( ocpp::CallError{
                call.message_id,
                ocpp::ErrorCode::generic_error,
                "The station is not in the list of the service.",
                nlohmann::json::object() } );
        }

        if ( outcome->change )
        {
            log_state_change( *outcome->change );
        }
        if ( outcome->unknown_connector )
        {
            text::write_log(
                text::LogLevel::info,
                "station " + station_id + " reported a connector that its profile does not have; it is not kept" );
        }

        ocpp::ServiceAnswer answer;
        answer.current_time = outcome->time;
        answer.boot = outcome->boot_accepted ? ocpp::BootAnswer::accepted : ocpp::BootAnswer::rejected;
        answer.heartbeat_interval_seconds = static_cast<int>( domain::heartbeat_interval.count() );
        try
        {
            return protocol_.write_answer( call.message_id, call.event, answer );
        }
        catch ( const ocpp::OcppError& error )
        {
            return ocpp::write_frame( ocpp::call_error_for( error ) );
        }
    }
}  // namespace ev_charging::infrastructure
