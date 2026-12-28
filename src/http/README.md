# http

HTTP server, router, request parsing, reply and error bodies, the check
of the administrator token that guards `/v1/` (`admin_token.h`), the
replies with the files of the page at `/ui/` (`static_files.h`), which
refuse every path that could leave the folder of the page, the body of
`POST /v1/stations` and the replies to the start of a station
(`start_station.h`), the replies of `GET /v1/languages` and the body of
`PUT /v1/languages` (`languages.h`), the reading of one JSON-RPC 2.0
message and the replies with its result or error for the MCP endpoint
(`json_rpc.h`), the replies of `POST /mcp` to `initialize`, `ping`,
`tools/list`, `tools/call` and the notifications and the refusal of a
request with the header `Origin` (`mcp.h`), the reading and the checks of
the description of a tool (`mcp_tools.h`), and the
WebSocket connections of the stations at `/stations/{id}/connection`
(`station_connections.h`): the check of the id, the token and the
subprotocol before the connection opens, and one open connection for
each station.
The only module that sees the HTTP library. Uses application.
