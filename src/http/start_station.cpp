#include "http/start_station.h"

#include "domain/utf8_text.h"

#include <nlohmann/json.hpp>

namespace ev_charging::http
{
    namespace
    {
        // The text field of the object with the name. Gives the default
        // when the field is not there and a default is given; throws
        // BodyError when the field is missing without a default, or is not
        // text.
        //
        std::string
        text_field( const nlohmann::json& object, const std::string& name, const std::string_view* default_value )
        {
            const auto field = object.find( name );
            if ( field == object.end() )
            {
                if ( default_value != nullptr )
                {
                    return std::string( *default_value );
                }

                throw BodyError( "The field " + name + " is required." );
            }

            if ( !field->is_string() )
            {
                throw BodyError( "The field " + name + " must be text." );
            }

            return field->get<std::string>();
        }

        // The number field of the object with the key, which is required.
        // A whole number such as 50 is a number too. Throws BodyError when
        // the field is missing or not a number; name is the full name of
        // the field for the message, "location.latitude".
        //
        double number_field( const nlohmann::json& object, const std::string& key, const std::string& name )
        {
            const auto field = object.find( key );
            if ( field == object.end() )
            {
                throw BodyError( "The field " + name + " is required." );
            }

            if ( !field->is_number() )
            {
                throw BodyError( "The field " + name + " must be a number." );
            }

            return field->get<double>();
        }

        // The place of the station from the field "location" of the body,
        // which is required: an object with the numbers "latitude" and
        // "longitude" and, when it is there, the text "address". The
        // ranges and the length are the rules of the domain, checked by
        // the use case.
        //
        domain::StationLocation location_field( const nlohmann::json& document )
        {
            const auto field = document.find( "location" );
            if ( field == document.end() )
            {
                throw BodyError( "The field location is required." );
            }

            if ( !field->is_object() )
            {
                throw BodyError( "The field location must be an object." );
            }

            domain::StationLocation location;
            location.latitude = number_field( *field, "latitude", "location.latitude" );
            location.longitude = number_field( *field, "longitude", "location.longitude" );

            const auto address = field->find( "address" );
            if ( address != field->end() )
            {
                if ( !address->is_string() )
                {
                    throw BodyError( "The field location.address must be text." );
                }
                location.address = address->get<std::string>();
            }

            return location;
        }

        // The message of a 400 reply for a place that breaks a rule: the
        // field and its rule.
        //
        std::string location_problem_message( const domain::LocationProblem problem )
        {
            using domain::LocationProblem;

            switch ( problem )
            {
                case LocationProblem::latitude_out_of_range:
                    return "The field location.latitude must be a number from -90 to 90.";
                case LocationProblem::longitude_out_of_range:
                    return "The field location.longitude must be a number from -180 to 180.";
                case LocationProblem::address_not_utf8:
                    return "The field location.address must be valid UTF-8.";
                case LocationProblem::address_too_long:
                    return "The field location.address must be at most " + std::to_string( domain::longest_address ) +
                           " characters.";
                case LocationProblem::address_has_control:
                    return "The field location.address may not hold control characters such as a line break.";
                case LocationProblem::none:
                    break;
            }

            return "The field location breaks its rules.";
        }
    }  // namespace

    StartStationBody read_start_station_body( const std::string_view body )
    {
        // The bytes are checked as UTF-8 before the JSON is parsed, so a
        // broken byte anywhere in the body, inside a text or not, gets a
        // message of its own. The server has refused a body above 64 KiB
        // already, without reading it.
        if ( !domain::is_valid_utf8( body ) )
        {
            throw BodyError( "The body is not valid UTF-8." );
        }

        // The JSON library refuses an escape such as "\ud800" that stands
        // for no character, so that is no valid text either.
        nlohmann::json document;
        try
        {
            document = nlohmann::json::parse( body );
        }
        catch ( const nlohmann::json::exception& )
        {
            throw BodyError( "The body is not valid JSON in UTF-8." );
        }

        if ( !document.is_object() )
        {
            throw BodyError( "The body must be a JSON object." );
        }

        StartStationBody request;
        request.name = text_field( document, "name", nullptr );
        request.profile = text_field( document, "profile", &application::default_profile_id );
        request.location = location_field( document );

        return request;
    }

    Reply start_station_reply( const application::StartOutcome& outcome, const StartStationBody& body )
    {
        using application::StartResult;

        switch ( outcome.result )
        {
            case StartResult::started:
                return station_started_reply( *outcome.station );
            case StartResult::invalid_name:
                return error_reply(
                    status_bad_request,
                    "invalid_request",
                    "The field name must be 1 to " + std::to_string( application::longest_station_name ) +
                        " characters: Latin letters, digits and -." );
            case StartResult::invalid_location:
                return error_reply(
                    status_bad_request, "invalid_request", location_problem_message( outcome.location_problem ) );
            case StartResult::profile_not_found:
                return error_reply(
                    status_not_found, "profile_not_found", "No station profile with id " + body.profile + "." );
            case StartResult::protocol_not_supported:
                return error_reply(
                    status_bad_request,
                    "invalid_request",
                    "Stations of the profile " + body.profile + " cannot be started yet: the service speaks only " +
                        std::string( domain::protocol_name( application::supported_protocol ) ) + "." );
            case StartResult::name_taken:
                return error_reply(
                    status_conflict, "station_name_taken", "A station with the name " + body.name + " exists." );
            case StartResult::limit_reached:
                return error_reply(
                    status_too_many_requests,
                    "station_limit_reached",
                    "The service runs the most stations it may, EVC_MAX_STATIONS; stop a station first." );
            case StartResult::runtime_unavailable:
                break;
        }

        return error_reply(
            status_service_unavailable,
            "station_runtime_unavailable",
            "The station could not be started; the details are in the log of the service." );
    }

    Reply invalid_body_reply( const BodyError& error )
    {
        return error_reply( status_bad_request, "invalid_request", error.what() );
    }
}  // namespace ev_charging::http
