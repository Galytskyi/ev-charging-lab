// The station side of the connection: the WebSocket client of the HTTP
// library, and the OCPP messages written with the protocol of the profile.
//
// One thread does everything. The client reads with a short timeout, so
// between two reads the station looks at the stop request and at the time:
// a stop is seen within a few tenths of a second, even while the station
// waits for an answer or for the next message.
//

#include "station_client.h"

#include "domain/station_events.h"
#include "domain/version.h"
#include "ocpp/frame.h"
#include "ocpp/messages_1_6.h"
#include "ocpp/protocol_1_6.h"
#include "program.h"
#include "text/log.h"

#include <chrono>
#include <httplib.h>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <variant>

namespace ev_charging::station
{
    namespace
    {
        // How long one read of the connection waits for a frame before the
        // station looks at the stop request and the time again.
        //
        constexpr std::chrono::milliseconds read_step( 200 );

        // How long the station waits for the TCP connection to the service.
        //
        constexpr std::chrono::seconds connect_timeout( 5 );

        // How long the station waits before it connects again when a
        // connection did not open or was lost. Every new connection starts
        // with BootNotification again.
        //
        constexpr std::chrono::seconds reconnect_delay( 5 );

        // How long the station waits for the answer to one of its messages.
        // OCPP sets no limit; a service that does not answer in this time
        // is taken as lost.
        //
        constexpr std::chrono::seconds answer_timeout( 30 );

        // The interval the station takes when the answer to BootNotification
        // gives 0: OCPP 1.6 leaves the choice to the station then, and this
        // is the interval the service gives.
        //
        constexpr std::chrono::seconds fallback_interval( 10 );

        // How an exchange on the connection ended.
        //
        enum class Outcome
        {
            done,     // The answer came, or the time of a wait passed
            refused,  // The service answered with CALLERROR, or an answer that cannot be read
            lost,     // The connection closed, or the service did not answer in time
            stopped,  // A stop was asked for
            ended     // The service closed the connection with code 1000: it is done with the station
        };

        // True when the exchange ended the session on the connection.
        //
        bool ends_session( const Outcome outcome )
        {
            return outcome == Outcome::lost || outcome == Outcome::stopped || outcome == Outcome::ended;
        }

        // The answer to one CALL of the station.
        //
        struct Answer
        {
            Outcome outcome = Outcome::done;
            nlohmann::json payload;  // The payload of the CALLRESULT, when outcome is done
        };

        // The word of a registration status in the log.
        //
        std::string_view status_word( const ocpp::v16::RegistrationStatus status )
        {
            switch ( status )
            {
                case ocpp::v16::RegistrationStatus::accepted:
                    return "Accepted";
                case ocpp::v16::RegistrationStatus::pending:
                    return "Pending";
                case ocpp::v16::RegistrationStatus::rejected:
                    return "Rejected";
            }

            return "an unknown status";
        }

        // The event that BootNotification carries.
        //
        domain::StationEvent boot_event( const StationSettings& settings )
        {
            domain::StationBooted booted;
            booted.vendor = std::string( station_vendor );
            booted.model = settings.profile.id;
            booted.firmware_version = std::string( domain::product_version() );

            return booted;
        }

        // One open connection to the service: the messages of the station
        // on it, from BootNotification on, until the connection is lost or
        // a stop is asked for.
        //
        class Session
        {
        public:
            Session(
                const StationSettings& settings,
                const StopRequest& stop,
                const ocpp::IOcppProtocol& protocol,
                httplib::ws::WebSocketClient& client,
                long& last_message_id )
                : settings_( settings ), stop_( stop ), protocol_( protocol ), client_( client ),
                  last_message_id_( last_message_id )
            {
            }

            // Boots the station and reports its connectors, then sends a
            // heartbeat every interval. Gives lost, stopped or ended.
            //
            Outcome run()
            {
                std::chrono::seconds interval = fallback_interval;
                const Outcome booted = boot( interval );
                if ( booted != Outcome::done )
                {
                    return booted;
                }

                for ( const domain::Connector& connector : settings_.profile.connectors )
                {
                    domain::ConnectorStateChanged available;
                    available.connector_id = connector.id;
                    available.state = domain::ConnectorState::available;
                    available.error = domain::ConnectorError::none;
                    const Answer answer = call( available );
                    if ( ends_session( answer.outcome ) )
                    {
                        return answer.outcome;
                    }
                }

                // A heartbeat that the service refuses changes nothing: the
                // next one goes after the interval as well.
                while ( true )
                {
                    const Outcome waited = wait( interval );
                    if ( waited != Outcome::done )
                    {
                        return waited;
                    }

                    const Answer answer = call( domain::StationHeartbeat{} );
                    if ( ends_session( answer.outcome ) )
                    {
                        return answer.outcome;
                    }
                }
            }

        private:
            // Sends BootNotification until the service accepts the station,
            // and gives the interval of the answer. A station that is
            // pending or rejected, or whose boot is refused, boots again
            // after the interval.
            //
            Outcome boot( std::chrono::seconds& interval )
            {
                while ( true )
                {
                    const Answer answer = call( boot_event( settings_ ) );
                    if ( ends_session( answer.outcome ) )
                    {
                        return answer.outcome;
                    }

                    interval = fallback_interval;
                    if ( answer.outcome == Outcome::done )
                    {
                        try
                        {
                            const auto response = ocpp::v16::read_boot_notification_response( answer.payload );
                            if ( response.interval_seconds > 0 )
                            {
                                interval = std::chrono::seconds( response.interval_seconds );
                            }
                            if ( response.status == ocpp::v16::RegistrationStatus::accepted )
                            {
                                log_info(
                                    "the service accepted the station; the interval is " +
                                    std::to_string( interval.count() ) + " s" );
                                return Outcome::done;
                            }

                            log_info(
                                "the service answered " + std::string( status_word( response.status ) ) +
                                "; the station boots again in " + std::to_string( interval.count() ) + " s" );
                        }
                        catch ( const ocpp::OcppError& error )
                        {
                            log_error(
                                std::string( "the answer to BootNotification cannot be read: " ) + error.what() +
                                "; the station boots again in " + std::to_string( interval.count() ) + " s" );
                        }
                    }

                    const Outcome waited = wait( interval );
                    if ( waited != Outcome::done )
                    {
                        return waited;
                    }
                }
            }

            // Sends the CALL of an event and waits for its answer.
            //
            Answer call( const domain::StationEvent& event )
            {
                const std::string message_id = std::to_string( ++last_message_id_ );
                std::string frame;
                try
                {
                    frame = protocol_.write_event( message_id, event );
                }
                catch ( const ocpp::OcppError& error )
                {
                    log_error( std::string( "a message cannot be written: " ) + error.what() );
                    return { Outcome::refused, {} };
                }

                log_info( settings_.station_id + " -> service: " + frame );
                if ( !client_.send( frame ) )
                {
                    return { Outcome::lost, {} };
                }

                const auto end = std::chrono::steady_clock::now() + answer_timeout;
                while ( std::chrono::steady_clock::now() < end )
                {
                    std::string text;
                    const Outcome read = read_frame( text );
                    if ( read != Outcome::done )
                    {
                        return { read, {} };
                    }
                    if ( text.empty() )
                    {
                        continue;
                    }

                    const std::optional<Answer> answer = take_frame( text, message_id );
                    if ( answer )
                    {
                        return *answer;
                    }
                }

                log_error(
                    "the service did not answer the message " + message_id + " in " +
                    std::to_string( answer_timeout.count() ) + " s" );
                return { Outcome::lost, {} };
            }

            // Keeps the connection for the time given: the frames that come
            // meanwhile are written to the output, and a CALL of the
            // service is answered.
            //
            Outcome wait( const std::chrono::seconds time )
            {
                const auto end = std::chrono::steady_clock::now() + time;
                while ( std::chrono::steady_clock::now() < end )
                {
                    std::string text;
                    const Outcome read = read_frame( text );
                    if ( read != Outcome::done )
                    {
                        return read;
                    }
                    if ( !text.empty() )
                    {
                        take_frame( text, {} );
                    }
                }

                return Outcome::done;
            }

            // Reads the next text frame for at most one read step. Gives
            // done with the text, or with empty text when nothing came;
            // ended when the service closed the connection with code 1000;
            // lost when it closed in any other way; stopped when a stop was
            // asked for.
            //
            Outcome read_frame( std::string& text )
            {
                if ( stop_.requested() )
                {
                    return Outcome::stopped;
                }

                const httplib::ws::ReadResult result = client_.read( text );
                if ( result == httplib::ws::Fail )
                {
                    // The service closes with 1000 only when it stops the
                    // station; every other close (1001 for a newer
                    // connection or a service that goes down, 1011 for a
                    // failure, or no close frame at all) is a break the
                    // station connects again after.
                    return client_.close_status() == httplib::ws::CloseStatus::Normal ? Outcome::ended : Outcome::lost;
                }
                if ( result != httplib::ws::Text )
                {
                    // A timeout, or a binary frame, which OCPP-J does not use.
                    text.clear();
                    return Outcome::done;
                }

                log_info( "service -> " + settings_.station_id + ": " + text );
                return Outcome::done;
            }

            // Handles one frame of the service. Gives the answer when the
            // frame answers the CALL with awaited_id; a CALL of the service
            // is answered with NotImplemented, since the station takes no
            // action of the service yet; anything else is only logged.
            //
            std::optional<Answer> take_frame( const std::string& text, const std::string& awaited_id )
            {
                ocpp::Frame frame;
                try
                {
                    frame = ocpp::read_frame( text );
                }
                catch ( const ocpp::OcppError& error )
                {
                    log_error( std::string( "the service sent a frame that cannot be read: " ) + error.what() );
                    return std::nullopt;
                }

                if ( const auto* call = std::get_if<ocpp::Call>( &frame ) )
                {
                    const std::string reply = ocpp::write_frame( ocpp::CallError{
                        call->message_id,
                        ocpp::ErrorCode::not_implemented,
                        "The station does not take " + call->action + " yet.",
                        nlohmann::json::object() } );
                    log_info( settings_.station_id + " -> service: " + reply );
                    client_.send( reply );
                    return std::nullopt;
                }

                if ( const auto* result = std::get_if<ocpp::CallResult>( &frame ) )
                {
                    if ( !awaited_id.empty() && result->message_id == awaited_id )
                    {
                        return Answer{ Outcome::done, result->payload };
                    }
                }
                else if ( const auto* error = std::get_if<ocpp::CallError>( &frame ) )
                {
                    if ( !awaited_id.empty() && error->message_id == awaited_id )
                    {
                        log_error(
                            "the service refused the message " + awaited_id + ": " +
                            std::string( ocpp::error_code_name( error->code ) ) + " " + error->description );
                        return Answer{ Outcome::refused, {} };
                    }
                }

                log_info( "the frame answers no message the station waits for; it is left" );
                return std::nullopt;
            }

            static void log_info( const std::string& message )
            {
                text::write_log( text::LogLevel::info, message );
            }

            static void log_error( const std::string& message )
            {
                text::write_log( text::LogLevel::error, message );
            }

            const StationSettings& settings_;
            const StopRequest& stop_;
            const ocpp::IOcppProtocol& protocol_;
            httplib::ws::WebSocketClient& client_;
            long& last_message_id_;  // The id of the last CALL, new for every CALL of the station
        };

        // Why a connection did not open, for the output.
        //
        std::string describe_refusal( const httplib::ws::Result& opened )
        {
            if ( opened.status() == 401 )
            {
                return "the service refused the id or the token (401)";
            }
            if ( opened.status() > 0 )
            {
                return "the service answered " + std::to_string( opened.status() );
            }

            return httplib::to_string( opened.error() );
        }
    }  // namespace

    int run_station( const StationSettings& settings, const StopRequest& stop )
    {
        const ocpp::Ocpp16Protocol protocol;
        const std::string subprotocol( protocol.subprotocol() );

        // The fields of BootNotification come from the profile, so a
        // profile that breaks a rule of the protocol is refused before the
        // station connects.
        try
        {
            protocol.write_event( "0", boot_event( settings ) );
        }
        catch ( const ocpp::OcppError& error )
        {
            text::write_log(
                text::LogLevel::error,
                std::string( station_profile_variable ) +
                    ": the profile cannot be sent in BootNotification: " + error.what() );
            return exit_settings_error;
        }

        httplib::ws::WebSocketClient client(
            settings.service_url, httplib::Headers{ { "Sec-WebSocket-Protocol", subprotocol } } );
        client.set_basic_auth( settings.station_id, settings.token );
        client.set_connection_timeout( connect_timeout );
        client.set_read_timeout( read_step );

        // The ids of the messages go on counting over every connection, so
        // no two CALLs of the station have the same id.
        long last_message_id = 0;
        const std::string again = "; the station connects again in " + std::to_string( reconnect_delay.count() ) + " s";
        while ( !stop.requested() )
        {
            text::write_log( text::LogLevel::info, "connecting to " + settings.service_url );
            const httplib::ws::Result opened = client.connect();
            if ( !opened )
            {
                text::write_log(
                    text::LogLevel::error,
                    "the connection to " + settings.service_url + " did not open: " + describe_refusal( opened ) +
                        again );
            }
            else if ( client.subprotocol() != subprotocol )
            {
                text::write_log(
                    text::LogLevel::error, "the service did not take the subprotocol " + subprotocol + again );
                client.close();
            }
            else
            {
                text::write_log( text::LogLevel::info, "connected with the subprotocol " + subprotocol );
                const Outcome outcome = Session( settings, stop, protocol, client, last_message_id ).run();
                client.close();
                if ( outcome == Outcome::stopped )
                {
                    break;
                }
                if ( outcome == Outcome::ended )
                {
                    text::write_log(
                        text::LogLevel::info,
                        "the service closed the connection with code 1000: it stopped the station" );
                    break;
                }

                text::write_log( text::LogLevel::info, "the connection to the service is lost" + again );
            }

            stop.wait( reconnect_delay );
        }

        return exit_success;
    }
}  // namespace ev_charging::station
