#include "ocpp/payload.h"

#include "domain/utf8_text.h"

#include <climits>
#include <cstdint>

namespace ev_charging::ocpp
{
    PayloadReader::PayloadReader( const nlohmann::json& payload, const std::initializer_list<std::string_view> fields )
        : payload_( payload )
    {
        if ( !payload_.is_object() )
        {
            throw OcppError( ErrorCode::formation_violation, "the payload must be an object in { }" );
        }
        for ( const auto& field : payload_.items() )
        {
            bool known = false;
            for ( const std::string_view name : fields )
            {
                known = known || name == field.key();
            }
            if ( !known )
            {
                throw error( ErrorCode::formation_violation, field.key(), "the message has no such field" );
            }
        }
    }

    std::string PayloadReader::text( const std::string_view name, const std::size_t longest ) const
    {
        return read_text( name, required( name ), longest );
    }

    std::optional<std::string>
    PayloadReader::optional_text( const std::string_view name, const std::size_t longest ) const
    {
        const nlohmann::json* value = find( name );
        if ( value == nullptr )
        {
            return std::nullopt;
        }

        return read_text( name, *value, longest );
    }

    int PayloadReader::whole_number( const std::string_view name, const int smallest ) const
    {
        const nlohmann::json& value = required( name );
        if ( !value.is_number_integer() )
        {
            throw error( ErrorCode::type_constraint_violation, name, "the value must be a whole number" );
        }
        // A number above the largest int64 is kept as unsigned; it is out
        // of range all the same.
        const bool above_int64 =
            value.is_number_unsigned() && value.get<std::uint64_t>() > static_cast<std::uint64_t>( INT64_MAX );
        const std::int64_t number = above_int64 ? INT64_MAX : value.get<std::int64_t>();
        if ( number < smallest || number > INT_MAX )
        {
            throw error(
                ErrorCode::property_constraint_violation,
                name,
                "the value must be from " + std::to_string( smallest ) + " to " + std::to_string( INT_MAX ) );
        }

        return static_cast<int>( number );
    }

    UtcTime PayloadReader::time( const std::string_view name ) const
    {
        return read_time( name, required( name ) );
    }

    std::optional<UtcTime> PayloadReader::optional_time( const std::string_view name ) const
    {
        const nlohmann::json* value = find( name );
        if ( value == nullptr )
        {
            return std::nullopt;
        }

        return read_time( name, *value );
    }

    const nlohmann::json* PayloadReader::find( const std::string_view name ) const
    {
        const auto found = payload_.find( std::string( name ) );

        return found == payload_.end() ? nullptr : &*found;
    }

    const nlohmann::json& PayloadReader::required( const std::string_view name ) const
    {
        const nlohmann::json* value = find( name );
        if ( value == nullptr )
        {
            throw error( ErrorCode::protocol_error, name, "the field is required" );
        }

        return *value;
    }

    std::string
    PayloadReader::read_text( const std::string_view name, const nlohmann::json& value, const std::size_t longest )
    {
        if ( !value.is_string() )
        {
            throw error( ErrorCode::type_constraint_violation, name, "the value must be text in quotes" );
        }
        std::string text = value.get<std::string>();
        if ( !domain::is_valid_utf8( text ) )
        {
            throw error( ErrorCode::type_constraint_violation, name, "the value is not valid UTF-8" );
        }
        if ( longest != std::string::npos && domain::count_characters( text ) > longest )
        {
            throw error(
                ErrorCode::type_constraint_violation,
                name,
                "the value must have at most " + std::to_string( longest ) + " characters" );
        }

        return text;
    }

    UtcTime PayloadReader::read_time( const std::string_view name, const nlohmann::json& value )
    {
        if ( !value.is_string() )
        {
            throw error( ErrorCode::type_constraint_violation, name, "the value must be a time in quotes" );
        }
        const std::optional<UtcTime> time = read_utc_time( value.get<std::string>() );
        if ( !time )
        {
            throw error(
                ErrorCode::type_constraint_violation,
                name,
                "the value must be a time in UTC, such as 2026-12-20T10:20:30Z" );
        }

        return *time;
    }

    OcppError PayloadReader::error( const ErrorCode code, const std::string_view name, const std::string& reason )
    {
        return OcppError( code, std::string( name ) + ": " + reason );
    }
}  // namespace ev_charging::ocpp
