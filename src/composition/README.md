# composition

Reads the settings, the station profiles and the MCP tools (`mcp_tools.h`:
the files of the folder `mcp` next to the program), picks the adapters,
wires the route groups, including the MCP endpoint (`mcp_routes.h`: the
token, the check of `Origin` and `POST /mcp`, whose tools call their
routes through the same router). The only module that knows all the others.
