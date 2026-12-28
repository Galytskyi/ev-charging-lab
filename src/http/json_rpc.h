#pragma once

// JSON-RPC 2.0, the message format of the MCP endpoint: the reading of one
// message from the body of a request, and the replies that carry a result
// or an error.
//
//   body --> read_json_rpc_message --> JsonRpcMessage: a request, a
//                 |                    notification or a response
//                 | the body breaks a rule
//                 v
//            JsonRpcError (code, message, id) --> json_rpc_error_reply
//
//   result of a request --> json_rpc_result_reply --> 200 {"jsonrpc":"2.0",
//                                                     "id":1,"result":{...}}
//
// answer_json_rpc does the whole round for an endpoint: it reads the
// message, takes a notification or a response with 202 and no body, and
// asks the methods of the endpoint for the result of a request.
//
// A message is one JSON object:
//
//   {"jsonrpc":"2.0","id":1,"method":"ping","params":{}}   a request
//   {"jsonrpc":"2.0","method":"notifications/initialized"} a notification
//   {"jsonrpc":"2.0","id":1,"result":{}}                    a response
//
// The id of a request is text or a whole number; 0 is an id like any
// other, and a message without an id is a notification. MCP allows no
// null id. A JSON array, a batch of messages, is refused: MCP sends one
// message to a request.
//
// Every reply is 200 with a JSON body: an error of JSON-RPC is a body with
// "error", not an HTTP error. The id and the params are passed as JSON
// text, so this header needs no JSON library.
//

#include "http/replies.h"
#include "http/router.h"

#include <functional>
#include <stdexcept>
#include <string>
#include <string_view>

namespace ev_charging::http
{
    // The error codes of JSON-RPC 2.0.
    //
    constexpr int json_rpc_parse_error = -32700;       // The body is not valid JSON in UTF-8
    constexpr int json_rpc_invalid_request = -32600;   // The JSON is not one message of JSON-RPC 2.0
    constexpr int json_rpc_method_not_found = -32601;  // No method has the name
    constexpr int json_rpc_invalid_params = -32602;    // The params do not fit the method
    constexpr int json_rpc_internal_error = -32603;    // The service failed to answer

    // The id of a reply to a message whose id could not be read.
    //
    constexpr std::string_view json_rpc_null_id = "null";

    // What a message is.
    //
    enum class JsonRpcKind
    {
        request,       // It has a method and an id, and waits for a reply
        notification,  // It has a method and no id; nothing replies to it
        response       // It has an id and a result or an error: the answer of the client to a request
    };

    // One message of JSON-RPC 2.0, read from a body.
    //
    struct JsonRpcMessage
    {
        JsonRpcKind kind = JsonRpcKind::request;
        std::string id;      // The id as compact JSON text, 7 or "abc"; empty for a notification
        std::string method;  // The name of the method; empty for a response
        std::string params;  // The params as compact JSON text, an object or an array; empty when there are none
    };

    // A message that breaks a rule of JSON-RPC, or a request its method
    // cannot answer: the code and the message of the error, and the id of
    // the request it replies to. what() gives the message.
    //
    class JsonRpcError : public std::runtime_error
    {
    public:
        // id is the id of the request as JSON text, json_rpc_null_id when
        // it could not be read.
        //
        JsonRpcError( int code, const std::string& message, std::string id = std::string( json_rpc_null_id ) );

        int code() const;
        const std::string& id() const;

    private:
        int code_;
        std::string id_;
    };

    // Reads one message from the body of a request. Throws JsonRpcError
    // with json_rpc_parse_error when the body is not valid UTF-8 or not
    // valid JSON, and with json_rpc_invalid_request when it is a batch, no
    // object, or an object that is not a message: "jsonrpc" is not "2.0",
    // the id is not text or a whole number, the method is not text, the
    // params are not an object or an array, or a message without a method
    // has no id or neither a result nor an error. The error carries the id
    // when it could be read.
    //
    JsonRpcMessage read_json_rpc_message( std::string_view body );

    // The reply to a request with its result: 200 and
    // {"jsonrpc":"2.0","id":<id>,"result":<result>}. id and result are
    // JSON text, as compact as given or more.
    //
    Reply json_rpc_result_reply( std::string_view id, std::string_view result );

    // The reply with an error: 200 and
    // {"jsonrpc":"2.0","id":<id>,"error":{"code":<code>,"message":"..."}}.
    // id is JSON text, json_rpc_null_id when the id of the request is not
    // known; the message may hold any text.
    //
    Reply json_rpc_error_reply( std::string_view id, int code, std::string_view message );

    // The reply with the error, with its code, message and id.
    //
    Reply json_rpc_error_reply( const JsonRpcError& error );

    // Gives the result of a request as compact JSON text, or throws
    // JsonRpcError with the code of its error and the id of the request.
    //
    using JsonRpcMethods = std::function<std::string( const JsonRpcMessage& request )>;

    // The reply of an endpoint of JSON-RPC to the body of a request:
    //
    //   the body is no message           200 and the error of the reading
    //   a notification or a response     202 without a body: nothing
    //                                    replies to them
    //   a request                        200 and the result of methods,
    //                                    or the error they threw
    //
    // An exception other than JsonRpcError is the error -32603 with a
    // fixed message, and what it said goes to log_error alone, so no
    // detail of a failure reaches the client. It never throws.
    //
    Reply answer_json_rpc( std::string_view body, const JsonRpcMethods& methods, const ErrorLog& log_error );
}  // namespace ev_charging::http
