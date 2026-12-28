#pragma once

// Reads the fields of the payload of one OCPP message, each with its type
// and its limits, and refuses a payload that breaks a rule with the error
// code of OCPP-J for that rule:
//
//   FormationViolation           a field that the message does not have
//   ProtocolError                a required field is missing
//   TypeConstraintViolation      a field of another type, text that is too
//                                long, a time that is not a time in UTC
//   PropertyConstraintViolation  a number out of its range, a word that is
//                                not one of the values of the field
//
// The messages of every OCPP version read their payloads with it.
//

#include "ocpp/frame.h"
#include "ocpp/utc_time.h"

#include <array>
#include <cstddef>
#include <initializer_list>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace ev_charging::ocpp
{
    // The words of the values of a field, such as "Accepted" for
    // RegistrationStatus::accepted.
    //
    template <typename Value, std::size_t size> using ValueNames = std::array<std::pair<Value, std::string_view>, size>;

    // The word of a value; every value of the type is in the list.
    //
    template <typename Value, std::size_t size>
    std::string_view name_of( const ValueNames<Value, size>& names, const Value value )
    {
        for ( const auto& [known, name] : names )
        {
            if ( known == value )
            {
                return name;
            }
        }

        return {};
    }

    // Reads the fields of one payload. Every reading function takes the
    // name of the field and gives its value, or throws OcppError with the
    // code of the rule that the value breaks and a description that names
    // the field.
    //
    class PayloadReader
    {
    public:
        // Starts to read a payload, a JSON object, whose fields may only
        // be the fields given. A field of another name is a
        // FormationViolation. Names are compared exactly: "Status" is not
        // "status".
        //
        PayloadReader( const nlohmann::json& payload, std::initializer_list<std::string_view> fields );

        // Text of at most longest characters (Unicode code points, not
        // bytes); empty text is allowed, as OCPP allows it.
        //
        std::string text( std::string_view name, std::size_t longest ) const;
        std::optional<std::string> optional_text( std::string_view name, std::size_t longest ) const;

        // A whole number from smallest up; it must fit an int.
        //
        int whole_number( std::string_view name, int smallest ) const;

        // A time in UTC, as read_utc_time reads it.
        //
        UtcTime time( std::string_view name ) const;
        std::optional<UtcTime> optional_time( std::string_view name ) const;

        // One of the words of a list of values.
        //
        template <typename Value, std::size_t size>
        Value choice( const std::string_view name, const ValueNames<Value, size>& names ) const
        {
            const std::string word = read_text( name, required( name ), std::string::npos );
            for ( const auto& [value, value_name] : names )
            {
                if ( value_name == word )
                {
                    return value;
                }
            }
            throw error(
                ErrorCode::property_constraint_violation, name, "the value is not one of the values of the field" );
        }

    private:
        const nlohmann::json* find( std::string_view name ) const;
        const nlohmann::json& required( std::string_view name ) const;
        static std::string read_text( std::string_view name, const nlohmann::json& value, std::size_t longest );
        static UtcTime read_time( std::string_view name, const nlohmann::json& value );
        static OcppError error( ErrorCode code, std::string_view name, const std::string& reason );

        const nlohmann::json& payload_;
    };
}  // namespace ev_charging::ocpp
