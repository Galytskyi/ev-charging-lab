#pragma once

// The route group of the MCP endpoint, which an AI client uses to read and
// call the tools of the service:
//
//   /mcp...           only with "Authorization: Bearer <admin_token>",
//                     401 unauthorized otherwise, as for /v1/; then a
//                     request with the header Origin, which a web page
//                     sends, is 403 origin_not_allowed
//   POST /mcp         one JSON-RPC message of MCP: initialize, ping,
//                     tools/list, tools/call and the notifications; the
//                     tools are the ones given, read from their files,
//                     and each calls its route of /v1/ through the same
//                     router, with the token of the request
//   GET /mcp          405 method_not_allowed: the service opens no
//                     stream of its own
//
// The guards keep every path that starts with /mcp, so a client without
// the token learns nothing about the paths there.
//

#include "http/mcp_tools.h"
#include "http/router.h"

#include <string>
#include <vector>

namespace ev_charging::composition
{
    // The name of the server in the reply to initialize.
    //
    constexpr const char* mcp_server_name = "ev-charging-lab";

    // Adds the guards and the route of the MCP endpoint to the router,
    // with the tools that tools/list gives. The server reports the version
    // of the product.
    //
    void add_mcp_routes( http::Router& router, const std::string& admin_token, std::vector<http::McpTool> tools );
}  // namespace ev_charging::composition
