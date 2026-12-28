#include "http/replies.h"

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>

namespace ev_charging::http
{
    namespace
    {
        // A JSON value that keeps its fields in the order they were added,
        // so a body reads in the order this file builds it: the id of a
        // profile first, its connectors last.
        //
        using Json = nlohmann::ordered_json;

        // The JSON value as compact text, the form every body takes. Text
        // that is not valid UTF-8, which a client may put in a path, has
        // each broken byte replaced by U+FFFD, so the body is still valid
        // JSON instead of an error.
        //
        std::string json_text( const Json& value )
        {
            constexpr int compact = -1;

            return value.dump( compact, ' ', false, Json::error_handler_t::replace );
        }

        // The largest power that is written as a whole number: far above
        // any power of a station, and well inside the whole numbers a
        // double holds exactly.
        //
        constexpr double largest_whole_power = 1e12;

        // A power in kW as a JSON number: a whole number without a
        // fraction, so 22 stays 22 and does not become 22.0; any other
        // number as it is, so 7.4 stays 7.4.
        //
        Json power_json( const double power_kw )
        {
            if ( std::floor( power_kw ) == power_kw && std::fabs( power_kw ) <= largest_whole_power )
            {
                return static_cast<std::int64_t>( power_kw );
            }

            return power_kw;
        }

        // One profile as the API shows it.
        //
        Json profile_json( const domain::StationProfile& profile )
        {
            Json connectors = Json::array();
            for ( const domain::Connector& connector : profile.connectors )
            {
                connectors.push_back(
                    { { "id", connector.id },
                      { "type", domain::connector_type_name( connector.type ) },
                      { "max_power_kw", power_json( connector.max_power_kw ) } } );
            }

            return {
                { "id", profile.id },
                { "title", profile.title },
                { "current", domain::current_name( profile.current ) },
                { "max_station_power_kw", power_json( profile.max_station_power_kw ) },
                { "protocol", domain::protocol_name( profile.protocol ) },
                { "connectors", connectors } };
        }

        // The time as the API writes it, "2026-12-20T10:20:30Z": the date
        // and the time in UTC to the second. gmtime_s of Windows and
        // gmtime_r of Linux are the forms of gmtime that do not share one
        // result between threads; their arguments come in a different
        // order.
        //
        std::string utc_time_text( const application::TimePoint time )
        {
            constexpr const char* time_format = "%Y-%m-%dT%H:%M:%SZ";
            constexpr std::size_t time_text_capacity = 21;  // The 20 characters and the null at the end

            const std::time_t seconds = std::chrono::system_clock::to_time_t( time );
            std::tm parts{};
#ifdef _WIN32
            gmtime_s( &parts, &seconds );
#else
            gmtime_r( &seconds, &parts );
#endif
            char text[time_text_capacity] = {};
            const std::size_t length = std::strftime( text, sizeof( text ), time_format, &parts );

            return std::string( text, length );
        }

        // The place of a station as the API shows it, or null for a station
        // without one: {"latitude":50.4501,"longitude":30.5234,
        // "address":"Київ"}, the address null when none was given.
        //
        Json location_json( const std::optional<domain::StationLocation>& location )
        {
            if ( !location )
            {
                return nullptr;
            }

            return {
                { "latitude", location->latitude },
                { "longitude", location->longitude },
                { "address", location->address ? Json( *location->address ) : Json() } };
        }

        // One station as the API shows it.
        //
        Json station_json( const application::Station& station )
        {
            Json connectors = Json::array();
            for ( const application::StationConnector& connector : station.connectors )
            {
                connectors.push_back(
                    { { "id", connector.id },
                      { "type", domain::connector_type_name( connector.type ) },
                      { "state", domain::connector_state_name( connector.state ) },
                      { "session", nullptr } } );
            }

            return {
                { "id", station.id },
                { "name", station.name },
                { "profile", station.profile_id },
                { "location", location_json( station.location ) },
                { "state", domain::station_state_name( station.state ) },
                { "last_heartbeat_at",
                  station.last_heartbeat_at ? Json( utc_time_text( *station.last_heartbeat_at ) ) : Json() },
                { "connectors", connectors } };
        }

        // One event of the log of a station as the API shows it.
        //
        Json station_event_json( const domain::StationLogEvent& event )
        {
            return {
                { "time", utc_time_text( event.time ) },
                { "kind", domain::log_event_kind_name( event.kind ) },
                { "connector", event.connector_id ? Json( *event.connector_id ) : Json() },
                { "from", event.from ? Json( domain::logged_state_name( *event.from ) ) : Json() },
                { "to", domain::logged_state_name( event.to ) } };
        }

        // A reply with a JSON body.
        //
        Reply json_reply( const int status, const Json& body )
        {
            Reply reply;
            reply.status = status;
            reply.content_type = std::string( json_content_type );
            reply.body = json_text( body );

            return reply;
        }
    }  // namespace

    Reply health_reply( const std::string_view version )
    {
        const Json body = { { "status", "ok" }, { "version", version } };

        return json_reply( status_ok, body );
    }

    Reply station_profiles_reply( const std::vector<domain::StationProfile>& profiles )
    {
        Json list = Json::array();
        for ( const domain::StationProfile& profile : profiles )
        {
            list.push_back( profile_json( profile ) );
        }

        return json_reply( status_ok, { { "profiles", list } } );
    }

    Reply stations_reply( const std::vector<application::Station>& stations )
    {
        Json list = Json::array();
        for ( const application::Station& station : stations )
        {
            list.push_back( station_json( station ) );
        }

        return json_reply( status_ok, { { "stations", list } } );
    }

    Reply station_reply( const application::Station& station )
    {
        return json_reply( status_ok, station_json( station ) );
    }

    Reply station_events_reply( const std::string_view station_id, const std::vector<domain::StationLogEvent>& events )
    {
        Json list = Json::array();
        for ( const domain::StationLogEvent& event : events )
        {
            list.push_back( station_event_json( event ) );
        }

        return json_reply( status_ok, { { "station_id", station_id }, { "events", list } } );
    }

    Reply station_started_reply( const application::Station& station )
    {
        const Json body = {
            { "id", station.id },
            { "name", station.name },
            { "state", domain::station_state_name( station.state ) },
            { "created_at", utc_time_text( station.created_at ) } };

        return json_reply( status_accepted, body );
    }

    Reply station_stopping_reply( const application::Station& station )
    {
        const Json body = {
            { "id", station.id }, { "name", station.name }, { "state", domain::station_state_name( station.state ) } };

        return json_reply( status_accepted, body );
    }

    Reply station_busy_reply( const std::string_view station_id )
    {
        return error_reply(
            status_conflict, "station_busy", "The station " + std::string( station_id ) + " is stopping already." );
    }

    Reply station_not_found_reply( const std::string_view station_id )
    {
        return error_reply(
            status_not_found, "station_not_found", "No station with id " + std::string( station_id ) + "." );
    }

    Reply redirect_reply( const std::string_view location )
    {
        Reply reply;
        reply.status = status_moved_permanently;
        reply.headers.emplace_back( "Location", std::string( location ) );

        return reply;
    }

    Reply error_reply( const int status, const std::string_view code, const std::string_view message )
    {
        const Json body = { { "error", { { "code", code }, { "message", message } } } };

        return json_reply( status, body );
    }
}  // namespace ev_charging::http
