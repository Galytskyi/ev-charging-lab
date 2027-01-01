#include "http/mcp_tools.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <map>
#include <nlohmann/json.hpp>
#include <regex>
#include <set>
#include <string_view>
#include <utility>

namespace ev_charging::http
{
    namespace
    {
        // A JSON value that keeps its fields in the order of the file, so
        // the inputSchema of a tool reads as its author wrote it.
        //
        using Json = nlohmann::ordered_json;

        // The end of the name of every tool file.
        //
        constexpr std::string_view tool_extension = ".json";

        // The longest name of a tool, in characters.
        //
        constexpr std::size_t longest_name = 64;

        // The methods a route of a tool may have.
        //
        constexpr std::array<std::string_view, 4> route_methods = { "GET", "POST", "PUT", "DELETE" };

        // The start of the path of every route a tool may call: the
        // versioned routes of the API, never the MCP endpoint itself.
        //
        constexpr std::string_view route_prefix = "/v1/";

        // The start of every message about a file.
        //
        std::string file_prefix( const McpToolFile& file )
        {
            return "MCP tool " + file.path + ": ";
        }

        // The error about one field of a file.
        //
        McpToolError field_error( const McpToolFile& file, const std::string& field, const std::string& problem )
        {
            return McpToolError( file_prefix( file ) + field + ": " + problem );
        }

        // The name of the file without its folder: the part after the
        // last "/" or "\".
        //
        std::string file_name_of( const std::string& path )
        {
            const std::size_t slash = path.find_last_of( "/\\" );

            return slash == std::string::npos ? path : path.substr( slash + 1 );
        }

        // True when the name is a name of a tool: a Latin letter in lower
        // case, then such letters, digits and "_", at most longest_name.
        // So it is the same as text and as a file name on every system.
        //
        bool is_tool_name( const std::string& name )
        {
            if ( name.empty() || name.size() > longest_name || name[0] < 'a' || name[0] > 'z' )
            {
                return false;
            }

            return std::all_of(
                name.begin(),
                name.end(),
                []( const char letter )
                {
                    return ( letter >= 'a' && letter <= 'z' ) || ( letter >= '0' && letter <= '9' ) || letter == '_';
                } );
        }

        // The field of the object, which must be there and be of the kind
        // that is_kind checks. Throws McpToolError that names the field
        // and the kind otherwise. field is the whole name of the field for
        // the message, such as "route.method"; the object is looked up by
        // its last part, "method".
        //
        // The name comes as std::string_view, by value: the result is a
        // reference into object, and a name that is a string literal then
        // makes no temporary std::string. With a temporary std::string, GCC
        // would warn that the result may refer to it
        // (-Wdangling-reference), which it does not.
        //
        template <typename IsKind>
        const Json& required_field(
            const McpToolFile& file,
            const Json& object,
            const std::string_view field,
            const char* kind,
            IsKind is_kind )
        {
            const auto value = object.find( std::string( field.substr( field.find_last_of( '.' ) + 1 ) ) );
            if ( value == object.end() )
            {
                throw field_error( file, std::string( field ), "the field is required" );
            }
            if ( !is_kind( *value ) )
            {
                throw field_error( file, std::string( field ), std::string( "must be " ) + kind );
            }

            return *value;
        }

        // The text field with the name, which must not be empty.
        //
        std::string required_text( const McpToolFile& file, const Json& object, const std::string& field )
        {
            const std::string text = required_field(
                                         file,
                                         object,
                                         field,
                                         "text",
                                         []( const Json& value )
                                         {
                                             return value.is_string();
                                         } )
                                         .get<std::string>();
            if ( text.empty() )
            {
                throw field_error( file, field, "must not be empty" );
            }

            return text;
        }

        // The object field with the name. The name is std::string_view for
        // the same reason as in required_field.
        //
        const Json& required_object( const McpToolFile& file, const Json& object, const std::string_view field )
        {
            return required_field(
                file,
                object,
                field,
                "an object",
                []( const Json& value )
                {
                    return value.is_object();
                } );
        }

        // The names in {...} of the path of a route, in their order:
        // "/v1/stations/{id}" gives "id". Throws McpToolError when a brace
        // is not closed, a name is empty, or a part such as "?" does not
        // belong to a path.
        //
        std::vector<std::string> path_arguments( const McpToolFile& file, const std::string& path )
        {
            const std::string field = "route.path";
            if ( path.compare( 0, route_prefix.size(), route_prefix ) != 0 )
            {
                throw field_error( file, field, "\"" + path + "\" must start with " + std::string( route_prefix ) );
            }
            if ( path.find_first_of( "?#" ) != std::string::npos )
            {
                throw field_error( file, field, "\"" + path + "\" must be a path without a query" );
            }

            std::vector<std::string> names;
            for ( std::size_t place = 0; place < path.size(); ++place )
            {
                if ( path[place] == '}' )
                {
                    throw field_error( file, field, "\"" + path + "\" has a } without {" );
                }
                if ( path[place] != '{' )
                {
                    continue;
                }

                const std::size_t end = path.find_first_of( "{}", place + 1 );
                if ( end == std::string::npos || path[end] != '}' )
                {
                    throw field_error( file, field, "\"" + path + "\" has a { without }" );
                }
                if ( end == place + 1 )
                {
                    throw field_error( file, field, "\"" + path + "\" has {} without a name" );
                }
                names.push_back( path.substr( place + 1, end - place - 1 ) );
                place = end;
            }

            return names;
        }

        // The arguments of the tool from its inputSchema, with the parts
        // of the path marked. Every part of the path must be a property
        // of the schema that is required, of the type "string" and with
        // a pattern that is a valid regular expression.
        //
        std::vector<McpToolArgument>
        read_arguments( const McpToolFile& file, const Json& schema, const std::vector<std::string>& in_path )
        {
            const auto type = schema.find( "type" );
            if ( type == schema.end() || *type != "object" )
            {
                throw field_error( file, "inputSchema.type", "must be \"object\"" );
            }

            const Json no_properties = Json::object();
            const auto properties_field = schema.find( "properties" );
            if ( properties_field != schema.end() && !properties_field->is_object() )
            {
                throw field_error( file, "inputSchema.properties", "must be an object" );
            }
            const Json& properties = properties_field == schema.end() ? no_properties : *properties_field;

            std::set<std::string> required;
            const auto required_names = schema.find( "required" );
            if ( required_names != schema.end() )
            {
                if ( !required_names->is_array() )
                {
                    throw field_error( file, "inputSchema.required", "must be a list of names" );
                }
                for ( const Json& name : *required_names )
                {
                    if ( !name.is_string() || !properties.contains( name.get<std::string>() ) )
                    {
                        throw field_error(
                            file, "inputSchema.required", name.dump() + " is not a property of inputSchema" );
                    }
                    required.insert( name.get<std::string>() );
                }
            }

            std::vector<McpToolArgument> arguments;
            for ( const auto& [name, property] : properties.items() )
            {
                const std::string field = "inputSchema.properties." + name;
                if ( !property.is_object() )
                {
                    throw field_error( file, field, "must be an object" );
                }

                McpToolArgument argument;
                argument.name = name;
                argument.in_path = std::find( in_path.begin(), in_path.end(), name ) != in_path.end();
                const auto pattern = property.find( "pattern" );
                if ( pattern != property.end() )
                {
                    if ( !pattern->is_string() )
                    {
                        throw field_error( file, field + ".pattern", "must be text" );
                    }
                    try
                    {
                        const std::regex compiled( pattern->get<std::string>(), std::regex::ECMAScript );
                    }
                    catch ( const std::regex_error& )
                    {
                        throw field_error( file, field + ".pattern", "is not a valid regular expression" );
                    }
                    argument.pattern = pattern->get<std::string>();
                }

                if ( argument.in_path )
                {
                    const auto property_type = property.find( "type" );
                    if ( property_type == property.end() || *property_type != "string" )
                    {
                        throw field_error( file, field + ".type", "must be \"string\" for a part of route.path" );
                    }
                    if ( !argument.pattern )
                    {
                        throw field_error( file, field + ".pattern", "is required for a part of route.path" );
                    }
                    if ( required.count( name ) == 0 )
                    {
                        throw field_error(
                            file, "inputSchema.required", "must hold " + name + ", a part of route.path" );
                    }
                }

                arguments.push_back( std::move( argument ) );
            }

            for ( const std::string& name : in_path )
            {
                if ( !properties.contains( name ) )
                {
                    throw field_error( file, "route.path", "{" + name + "} is not a property of inputSchema" );
                }
            }

            return arguments;
        }
    }  // namespace

    McpTool parse_mcp_tool( const McpToolFile& file )
    {
        Json document;
        try
        {
            document = Json::parse( file.content );
        }
        catch ( const Json::parse_error& error )
        {
            throw McpToolError( file_prefix( file ) + "the file is not valid JSON in UTF-8: " + error.what() );
        }
        if ( !document.is_object() )
        {
            throw McpToolError( file_prefix( file ) + "the file must hold one JSON object" );
        }

        const Json& version = required_field(
            file,
            document,
            "schema_version",
            "a whole number",
            []( const Json& value )
            {
                return value.is_number_integer();
            } );
        if ( version != mcp_tool_schema_version )
        {
            throw field_error(
                file,
                "schema_version",
                version.dump() + " is not a version this service reads (" + std::to_string( mcp_tool_schema_version ) +
                    ")" );
        }

        McpTool tool;
        tool.name = required_text( file, document, "name" );
        if ( !is_tool_name( tool.name ) )
        {
            throw field_error(
                file,
                "name",
                "\"" + tool.name +
                    "\" must be a Latin letter in lower case, then such letters, digits and _, at most " +
                    std::to_string( longest_name ) );
        }
        if ( file_name_of( file.path ) != tool.name + std::string( tool_extension ) )
        {
            throw field_error(
                file,
                "name",
                "\"" + tool.name + "\" must be the name of the file without " + std::string( tool_extension ) );
        }
        tool.title = required_text( file, document, "title" );
        tool.description = required_text( file, document, "description" );

        const Json& route = required_object( file, document, "route" );
        tool.method = required_text( file, route, "route.method" );
        if ( std::find( route_methods.begin(), route_methods.end(), tool.method ) == route_methods.end() )
        {
            throw field_error( file, "route.method", "\"" + tool.method + "\" is not GET, POST, PUT or DELETE" );
        }
        tool.path = required_text( file, route, "route.path" );

        const Json& schema = required_object( file, document, "inputSchema" );
        tool.arguments = read_arguments( file, schema, path_arguments( file, tool.path ) );
        tool.input_schema = schema.dump();

        // The note may be left out; when it is there, it is a sentence.
        if ( document.contains( "success_note" ) )
        {
            tool.success_note = required_text( file, document, "success_note" );
        }

        return tool;
    }

    std::vector<McpTool> parse_mcp_tools( const std::vector<McpToolFile>& files )
    {
        std::vector<McpTool> tools;
        std::map<std::string, std::string> path_of_name;
        for ( const McpToolFile& file : files )
        {
            McpTool tool = parse_mcp_tool( file );

            const auto [first, added] = path_of_name.emplace( tool.name, file.path );
            if ( !added )
            {
                throw field_error( file, "name", "\"" + tool.name + "\" is also the name of " + first->second );
            }

            tools.push_back( std::move( tool ) );
        }

        std::sort(
            tools.begin(),
            tools.end(),
            []( const McpTool& left, const McpTool& right )
            {
                return left.name < right.name;
            } );

        return tools;
    }
}  // namespace ev_charging::http
