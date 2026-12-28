#include "composition/mcp_routes.h"

#include "domain/version.h"
#include "http/admin_token.h"
#include "http/mcp.h"
#include "text/log.h"

#include <string_view>
#include <utility>

namespace ev_charging::composition
{
    void add_mcp_routes( http::Router& router, const std::string& admin_token, std::vector<http::McpTool> tools )
    {
        // The token first, so a client without it is not told about the
        // check of Origin either.
        router.add_guard( http::mcp_path, http::admin_token_guard( admin_token ) );
        router.add_guard( http::mcp_path, http::mcp_origin_guard() );

        const http::McpServerInfo server{ mcp_server_name, std::string( domain::product_version() ) };
        // A tool calls its route through the router that answers the
        // request to /mcp, so the token, the routes and their checks are
        // those of every client of the API.
        router.add_route_with_router(
            "POST",
            http::mcp_path,
            [server, tools = std::move( tools )]( const http::Request& request, const http::Router& routes )
            {
                return http::mcp_reply(
                    request,
                    server,
                    tools,
                    routes,
                    []( const std::string_view message )
                    {
                        text::write_log( text::LogLevel::error, message );
                    } );
            } );
    }
}  // namespace ev_charging::composition
