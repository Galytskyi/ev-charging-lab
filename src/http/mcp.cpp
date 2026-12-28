#include "http/mcp.h"

#include "http/json_rpc.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <nlohmann/json.hpp>
#include <optional>
#include <regex>
#include <string>
#include <utility>

namespace ev_charging::http
{
    namespace
    {
        // A JSON value that keeps its fields in the order they were added,
        // so a result reads in the order of MCP: the protocol version
        // first, the server last.
        //
        using Json = nlohmann::ordered_json;

        // The versions of MCP the service speaks, the newest first. They
        // send the same messages over Streamable HTTP, one message to a
        // request. 2025-03-26 is not spoken: it asks a server to accept a
        // batch of messages, which the service refuses.
        //
        constexpr std::array<std::string_view, 2> spoken_versions = { mcp_newest_protocol_version, "2025-06-18" };

        // The versions the service speaks as a sentence: "2025-11-25 and
        // 2025-06-18".
        //
        std::string spoken_versions_text()
        {
            std::string text;
            for ( std::size_t place = 0; place < spoken_versions.size(); ++place )
            {
                if ( place > 0 )
                {
                    text += place + 1 == spoken_versions.size() ? " and " : ", ";
                }
                text += spoken_versions[place];
            }

            return text;
        }

        // The JSON value as compact text, which the reply of JSON-RPC
        // takes.
        //
        std::string json_text( const Json& value )
        {
            constexpr int compact = -1;

            return value.dump( compact, ' ', false, Json::error_handler_t::replace );
        }

        // The params of the request as an object: an empty one when the
        // request has none. Throws JsonRpcError with -32602 when they are
        // an array, as every method of MCP takes an object.
        //
        Json params_of( const JsonRpcMessage& request )
        {
            if ( request.params.empty() )
            {
                return Json::object();
            }

            Json params = Json::parse( request.params );
            if ( !params.is_object() )
            {
                throw JsonRpcError( json_rpc_invalid_params, "The params must be an object.", request.id );
            }

            return params;
        }

        // The text field of the params with the name. Throws JsonRpcError
        // with -32602, which names the method and the field, when it is
        // missing or not text.
        //
        std::string required_text( const Json& params, const std::string& name, const JsonRpcMessage& request )
        {
            const auto field = params.find( name );
            if ( field == params.end() || !field->is_string() )
            {
                throw JsonRpcError(
                    json_rpc_invalid_params,
                    "The params of " + request.method + " need " + name + " as text.",
                    request.id );
            }

            return field->get<std::string>();
        }

        // The result of initialize: the version the client asks for when
        // the service speaks it, the newest one otherwise; the tools as
        // the one capability; and the name and the version of the server.
        // The capabilities and the information of the client are not
        // read.
        //
        Json initialize_result( const Json& params, const JsonRpcMessage& request, const McpServerInfo& server )
        {
            const std::string asked = required_text( params, "protocolVersion", request );
            const std::string_view version =
                speaks_mcp_protocol_version( asked ) ? std::string_view( asked ) : mcp_newest_protocol_version;

            return {
                { "protocolVersion", version },
                { "capabilities", { { "tools", Json::object() } } },
                { "serverInfo", { { "name", server.name }, { "version", server.version } } } };
        }

        // The result of tools/list: every tool, each with its name, its
        // title, its description and its inputSchema as its file has
        // them.
        //
        Json tools_list_result( const std::vector<McpTool>& tools )
        {
            Json list = Json::array();
            for ( const McpTool& tool : tools )
            {
                list.push_back(
                    { { "name", tool.name },
                      { "title", tool.title },
                      { "description", tool.description },
                      { "inputSchema", Json::parse( tool.input_schema ) } } );
            }

            return { { "tools", list } };
        }

        // What a request to the endpoint needs besides its message: the
        // name of the server, the tools, the HTTP request that carried the
        // message, whose token a tool sends on, and the router that
        // answers the requests of the tools.
        //
        struct Endpoint
        {
            const McpServerInfo& server;
            const std::vector<McpTool>& tools;
            const Request& request;
            const Router& router;
        };

        // The methods of the routes that take no body; a tool sends its
        // arguments to the other ones as the body.
        //
        bool takes_no_body( const std::string& method )
        {
            return method == "GET" || method == "DELETE";
        }

        // The reply the route of the tool gives to the arguments. The
        // arguments of the path are checked first, as the route would
        // check a body: one that is missing, not text or not of its
        // pattern is 400 invalid_request that names the field, and no
        // request is sent. The request carries the token of the request to
        // the endpoint, and goes through the router with its guards, as a
        // request of any client does.
        //
        Reply route_reply( const McpTool& tool, const Json& arguments, const Endpoint& endpoint )
        {
            std::string path = tool.path;
            Json body = Json::object();
            for ( const McpToolArgument& argument : tool.arguments )
            {
                const auto value = arguments.find( argument.name );
                if ( !argument.in_path )
                {
                    if ( value != arguments.end() )
                    {
                        body[argument.name] = *value;
                    }
                    continue;
                }

                if ( value == arguments.end() )
                {
                    return error_reply(
                        status_bad_request, "invalid_request", "The field " + argument.name + " is required." );
                }
                if ( !value->is_string() )
                {
                    return error_reply(
                        status_bad_request, "invalid_request", "The field " + argument.name + " must be text." );
                }
                const std::string text = value->get<std::string>();
                if ( argument.pattern &&
                     !std::regex_match( text, std::regex( *argument.pattern, std::regex::ECMAScript ) ) )
                {
                    return error_reply(
                        status_bad_request,
                        "invalid_request",
                        "The field " + argument.name + " must match " + *argument.pattern + "." );
                }

                const std::string part = "{" + argument.name + "}";
                for ( std::size_t place = path.find( part ); place != std::string::npos;
                      place = path.find( part, place + text.size() ) )
                {
                    path.replace( place, part.size(), text );
                }
            }

            Request request;
            request.method = tool.method;
            request.path = path;
            request.authorization = endpoint.request.authorization;
            if ( !takes_no_body( tool.method ) )
            {
                request.body = json_text( body );
            }

            return endpoint.router.answer( request );
        }

        // The result of a tool from the reply of its route: the body as
        // one text, the same body as JSON in structuredContent when it is
        // an object, and isError true for a reply that is not 2xx, so an
        // error of the API, with its code and message, is an error of the
        // tool. After a success, the note of the tool, when it has one,
        // follows the body as a second text, such as "The station is
        // starting. Call get_station ...".
        //
        Json tool_result( const McpTool& tool, const Reply& reply )
        {
            Json result = { { "content", Json::array( { { { "type", "text" }, { "text", reply.body } } } ) } };

            constexpr bool no_exceptions = false;
            Json body = Json::parse( reply.body, nullptr, no_exceptions );
            if ( body.is_object() )
            {
                result["structuredContent"] = std::move( body );
            }
            // The statuses of success are 200 to 299.
            constexpr int first_status_after_success = 300;
            const bool is_error = reply.status < status_ok || reply.status >= first_status_after_success;
            if ( !is_error && !tool.success_note.empty() )
            {
                result["content"].push_back( { { "type", "text" }, { "text", tool.success_note } } );
            }
            result["isError"] = is_error;

            return result;
        }

        // The result of tools/call: the tool with the name calls its route
        // with the arguments. Throws JsonRpcError with -32602 when no tool
        // has the name, or when the arguments are not an object; no
        // arguments are an empty object.
        //
        Json tool_call_result( const Json& params, const JsonRpcMessage& request, const Endpoint& endpoint )
        {
            const std::string name = required_text( params, "name", request );
            const auto tool = std::find_if(
                endpoint.tools.begin(),
                endpoint.tools.end(),
                [&name]( const McpTool& candidate )
                {
                    return candidate.name == name;
                } );
            if ( tool == endpoint.tools.end() )
            {
                throw JsonRpcError( json_rpc_invalid_params, "No tool is named " + name + ".", request.id );
            }

            const Json no_arguments = Json::object();
            const auto arguments = params.find( "arguments" );
            if ( arguments != params.end() && !arguments->is_object() )
            {
                throw JsonRpcError(
                    json_rpc_invalid_params, "The arguments of tools/call must be an object.", request.id );
            }

            return tool_result(
                *tool, route_reply( *tool, arguments == params.end() ? no_arguments : *arguments, endpoint ) );
        }

        // The result of a request by its method. Throws JsonRpcError with
        // -32601 for a method the service does not know, and with -32602
        // for params that do not fit the method.
        //
        Json result_of( const JsonRpcMessage& request, const Endpoint& endpoint )
        {
            if ( request.method == "initialize" )
            {
                return initialize_result( params_of( request ), request, endpoint.server );
            }
            if ( request.method == "ping" )
            {
                params_of( request );
                return Json::object();
            }
            if ( request.method == "tools/list" )
            {
                // The list is one page, so a cursor of the client is not
                // read.
                params_of( request );
                return tools_list_result( endpoint.tools );
            }
            if ( request.method == "tools/call" )
            {
                return tool_call_result( params_of( request ), request, endpoint );
            }

            throw JsonRpcError( json_rpc_method_not_found, "No method is named " + request.method + ".", request.id );
        }
    }  // namespace

    bool speaks_mcp_protocol_version( const std::string_view version )
    {
        for ( const std::string_view spoken : spoken_versions )
        {
            if ( version == spoken )
            {
                return true;
            }
        }

        return false;
    }

    Reply mcp_reply(
        const Request& request,
        const McpServerInfo& server,
        const std::vector<McpTool>& tools,
        const Router& router,
        const ErrorLog& log_error )
    {
        // A client sends the header after initialize. A newer client that
        // sends a version without the handshake gets 400 with the error
        // body of the service, not a JSON-RPC error, and may go on with
        // initialize in a version both speak.
        if ( !request.mcp_protocol_version.empty() && !speaks_mcp_protocol_version( request.mcp_protocol_version ) )
        {
            return error_reply(
                status_bad_request,
                "invalid_request",
                "The MCP protocol version " + request.mcp_protocol_version + " is not spoken; the service speaks " +
                    spoken_versions_text() + "." );
        }

        // A notification, notifications/initialized or any other, and a
        // response of the client get 202 there: the service keeps no state
        // they could change, and sends no request of its own.
        const Endpoint endpoint{ server, tools, request, router };
        return answer_json_rpc(
            request.body,
            [&endpoint]( const JsonRpcMessage& message )
            {
                return json_text( result_of( message, endpoint ) );
            },
            log_error );
    }

    Reply origin_not_allowed_reply()
    {
        return error_reply(
            status_forbidden,
            "origin_not_allowed",
            "The MCP endpoint does not take requests of web pages, which carry the header Origin." );
    }

    Guard mcp_origin_guard()
    {
        return []( const Request& request ) -> std::optional<Reply>
        {
            if ( request.origin.empty() )
            {
                return std::nullopt;
            }

            return origin_not_allowed_reply();
        };
    }
}  // namespace ev_charging::http
