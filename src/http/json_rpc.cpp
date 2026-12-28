#include "http/json_rpc.h"

#include "domain/utf8_text.h"

#include <exception>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <utility>

namespace ev_charging::http
{
    namespace
    {
        // A JSON value that keeps its fields in the order they were added,
        // so a reply reads "jsonrpc", "id", "result", and a result keeps
        // the order of the text it was given in.
        //
        using Json = nlohmann::ordered_json;

        // The version of JSON-RPC every message names in "jsonrpc".
        //
        constexpr std::string_view json_rpc_version = "2.0";

        // The JSON value as compact text. A broken byte of UTF-8, which
        // only a message made by the service could hold, becomes U+FFFD, so
        // the body is still valid JSON instead of an error.
        //
        std::string json_text( const Json& value )
        {
            constexpr int compact = -1;

            return value.dump( compact, ' ', false, Json::error_handler_t::replace );
        }

        // The reply with a JSON-RPC body: 200, whatever the body holds.
        //
        Reply json_rpc_reply( const Json& body )
        {
            Reply reply;
            reply.status = status_ok;
            reply.content_type = std::string( json_content_type );
            reply.body = json_text( body );

            return reply;
        }

        // The id of the message as JSON text, or nothing when the message
        // has no id. Throws JsonRpcError when the id is there but is not
        // text or a whole number: null, a fraction, true or an object.
        //
        std::optional<std::string> id_of( const Json& message )
        {
            const auto id = message.find( "id" );
            if ( id == message.end() )
            {
                return std::nullopt;
            }

            if ( !id->is_string() && !id->is_number_integer() )
            {
                throw JsonRpcError( json_rpc_invalid_request, "The field id must be text or a whole number." );
            }

            return json_text( *id );
        }
    }  // namespace

    JsonRpcError::JsonRpcError( const int code, const std::string& message, std::string id )
        : std::runtime_error( message ), code_( code ), id_( std::move( id ) )
    {
    }

    int JsonRpcError::code() const
    {
        return code_;
    }

    const std::string& JsonRpcError::id() const
    {
        return id_;
    }

    JsonRpcMessage read_json_rpc_message( const std::string_view body )
    {
        // The bytes are checked as UTF-8 before the JSON is parsed, so a
        // broken byte anywhere in the body gets a message of its own. The
        // server has refused a body above 64 KiB already, without reading
        // it.
        if ( !domain::is_valid_utf8( body ) )
        {
            throw JsonRpcError( json_rpc_parse_error, "The body is not valid UTF-8." );
        }

        Json document;
        try
        {
            document = Json::parse( body );
        }
        catch ( const Json::exception& )
        {
            throw JsonRpcError( json_rpc_parse_error, "The body is not valid JSON." );
        }

        if ( document.is_array() )
        {
            throw JsonRpcError(
                json_rpc_invalid_request, "A batch of messages is not supported; send one message in each request." );
        }
        if ( !document.is_object() )
        {
            throw JsonRpcError( json_rpc_invalid_request, "A message must be a JSON object." );
        }

        JsonRpcMessage message;
        const std::optional<std::string> id = id_of( document );
        const std::string reply_id = id ? *id : std::string( json_rpc_null_id );

        const auto version = document.find( "jsonrpc" );
        if ( version == document.end() || !version->is_string() || version->get<std::string>() != json_rpc_version )
        {
            throw JsonRpcError( json_rpc_invalid_request, "The field jsonrpc must be \"2.0\".", reply_id );
        }

        const auto method = document.find( "method" );
        if ( method == document.end() )
        {
            // A response of the client: the id of the request of the
            // service it answers, and its result or its error.
            if ( !id || ( !document.contains( "result" ) && !document.contains( "error" ) ) )
            {
                throw JsonRpcError(
                    json_rpc_invalid_request,
                    "A message needs a method, or an id with a result or an error.",
                    reply_id );
            }

            message.kind = JsonRpcKind::response;
            message.id = *id;

            return message;
        }

        if ( !method->is_string() )
        {
            throw JsonRpcError( json_rpc_invalid_request, "The field method must be text.", reply_id );
        }

        const auto params = document.find( "params" );
        if ( params != document.end() )
        {
            if ( !params->is_object() && !params->is_array() )
            {
                throw JsonRpcError(
                    json_rpc_invalid_request, "The field params must be an object or an array.", reply_id );
            }
            message.params = json_text( *params );
        }

        message.kind = id ? JsonRpcKind::request : JsonRpcKind::notification;
        message.id = id ? *id : std::string();
        message.method = method->get<std::string>();

        return message;
    }

    Reply json_rpc_result_reply( const std::string_view id, const std::string_view result )
    {
        return json_rpc_reply(
            { { "jsonrpc", json_rpc_version }, { "id", Json::parse( id ) }, { "result", Json::parse( result ) } } );
    }

    Reply json_rpc_error_reply( const std::string_view id, const int code, const std::string_view message )
    {
        return json_rpc_reply(
            { { "jsonrpc", json_rpc_version },
              { "id", Json::parse( id ) },
              { "error", { { "code", code }, { "message", message } } } } );
    }

    Reply json_rpc_error_reply( const JsonRpcError& error )
    {
        return json_rpc_error_reply( error.id(), error.code(), error.what() );
    }

    Reply answer_json_rpc( const std::string_view body, const JsonRpcMethods& methods, const ErrorLog& log_error )
    {
        JsonRpcMessage message;
        try
        {
            message = read_json_rpc_message( body );
        }
        catch ( const JsonRpcError& error )
        {
            return json_rpc_error_reply( error );
        }

        if ( message.kind != JsonRpcKind::request )
        {
            Reply accepted;
            accepted.status = status_accepted;

            return accepted;
        }

        try
        {
            return json_rpc_result_reply( message.id, methods( message ) );
        }
        catch ( const JsonRpcError& error )
        {
            return json_rpc_error_reply( error );
        }
        catch ( const std::exception& error )
        {
            // The id and the method are written as JSON text, so a line
            // break the client put in them is an escape and cannot break
            // the line of the log.
            if ( log_error )
            {
                log_error(
                    "the JSON-RPC request " + message.id + " of the method " + json_text( Json( message.method ) ) +
                    " failed: " + error.what() );
            }

            return json_rpc_error_reply(
                message.id, json_rpc_internal_error, "The service failed to answer the request." );
        }
    }
}  // namespace ev_charging::http
