#include "composition/mcp_tools.h"

#include "infrastructure/folder_files.h"
#include "infrastructure/paths.h"

#include <cstddef>
#include <ios>
#include <optional>
#include <system_error>
#include <utility>

namespace ev_charging::composition
{
    namespace
    {
        // The end of the name of every tool file.
        //
        constexpr const char* tool_extension = ".json";
    }  // namespace

    McpTools read_mcp_tools( const std::filesystem::path& folder )
    {
        const std::string folder_text = "the folder of MCP tools " + infrastructure::path_to_utf8( folder );

        std::optional<std::vector<infrastructure::FolderFile>> files;
        try
        {
            files = infrastructure::read_files_of_folder( folder, tool_extension );
        }
        catch ( const std::ios_base::failure& error )
        {
            throw http::McpToolError( folder_text + ": " + error.what() );
        }
        if ( !files )
        {
            throw http::McpToolError( folder_text + " does not exist or cannot be read" );
        }
        if ( files->empty() )
        {
            throw http::McpToolError(
                folder_text + " holds no tool; each tool is a file *" + std::string( tool_extension ) );
        }

        std::vector<http::McpToolFile> tool_files;
        for ( infrastructure::FolderFile& file : *files )
        {
            tool_files.push_back(
                http::McpToolFile{ infrastructure::path_to_utf8( file.path ), std::move( file.content ) } );
        }

        return McpTools{ folder, http::parse_mcp_tools( tool_files ) };
    }

    McpTools read_mcp_tools_of_program()
    {
        std::filesystem::path folder;
        try
        {
            folder = infrastructure::program_folder() / mcp_tool_folder_name;
        }
        catch ( const std::system_error& error )
        {
            throw http::McpToolError( std::string( "the folder of MCP tools cannot be found: " ) + error.what() );
        }

        return read_mcp_tools( folder );
    }

    std::string describe_mcp_tools( const McpTools& tools )
    {
        std::string text = "MCP tools in " + infrastructure::path_to_utf8( tools.folder ) + ":";
        for ( std::size_t place = 0; place < tools.tools.size(); ++place )
        {
            text += place == 0 ? " " : ", ";
            text += tools.tools[place].name;
        }
        text += '\n';

        return text;
    }
}  // namespace ev_charging::composition
