#pragma once

// The MCP endpoint at POST /mcp: the Model Context Protocol over its
// transport Streamable HTTP, with one JSON-RPC message in the body of each
// request and one JSON reply, never a stream.
//
//   POST /mcp --> the header MCP-Protocol-Version: another version --> 400
//       |
//       v
//   answer_json_rpc --> broken --> 200 JSON-RPC error -32700, -32600
//       |
//       | a notification or a response of the client --> 202, no body
//       v
//   a request:  initialize   --> the protocol version, the capabilities
//                                and the name and the version of the server
//               ping         --> {}
//               tools/list   --> {"tools":[...]}: the tools given, each
//                                with its name, title, description and
//                                inputSchema
//               tools/call   --> the tool sends the request of its route
//                                through the router, with the token of
//                                this request, and gives the reply as
//                                its result; isError when it is not 2xx
//               other        --> -32601
//
// The service speaks MCP 2025-11-25, the newest version with the handshake
// initialize, and takes 2025-06-18 too, whose messages over this transport
// are the same. 2025-03-26 is not spoken, as it asks a server to accept a
// batch of messages. initialize answers the version the client asks for
// when it is one of these two, and the newest one for any other, as MCP
// asks. No session is kept: each request is answered alone, also one
// before initialize, and no Mcp-Session-Id is given.
//
// The administrator token is checked before, by the guard of the route
// group; the guard of mcp_origin_guard refuses the requests of web pages.
//

#include "http/mcp_tools.h"
#include "http/replies.h"
#include "http/router.h"

#include <string>
#include <string_view>
#include <vector>

namespace ev_charging::http
{
    // The path of the MCP endpoint.
    //
    constexpr std::string_view mcp_path = "/mcp";

    // The newest version of MCP the service speaks, which initialize
    // answers to a client that asks for a version the service does not
    // speak.
    //
    constexpr std::string_view mcp_newest_protocol_version = "2025-11-25";

    // True when the service speaks the version of MCP: 2025-11-25 or
    // 2025-06-18.
    //
    bool speaks_mcp_protocol_version( std::string_view version );

    // The name and the version the server gives in the reply to
    // initialize: "ev-charging-lab" and the version of the product.
    //
    struct McpServerInfo
    {
        std::string name;
        std::string version;
    };

    // The reply of POST /mcp to the request, with the tools that
    // tools/list gives and tools/call calls through the router:
    //
    //   400 invalid_request  the header MCP-Protocol-Version names a
    //                        version the service does not speak
    //   202 without a body   the body is a notification, or a response
    //                        of the client
    //   200 JSON-RPC         the result of a request, or its error
    //
    // A method that fails with an exception is the error -32603 with a
    // fixed message; what the exception said goes to log_error alone. The
    // reply never throws.
    //
    Reply mcp_reply(
        const Request& request,
        const McpServerInfo& server,
        const std::vector<McpTool>& tools,
        const Router& router,
        const ErrorLog& log_error );

    // The reply to a request with the header Origin: 403
    // origin_not_allowed. A browser adds the header to every POST of a
    // web page, and a program such as an MCP client sends none.
    //
    Reply origin_not_allowed_reply();

    // The guard that refuses every request with the header Origin with
    // origin_not_allowed_reply, so no web page reaches the endpoint, also
    // not one whose host name was made to point at the service. The
    // requests without the header go on.
    //
    Guard mcp_origin_guard();
}  // namespace ev_charging::http
