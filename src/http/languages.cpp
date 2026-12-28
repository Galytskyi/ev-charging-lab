#include "http/languages.h"

#include "domain/utf8_text.h"

#include <cstddef>
#include <nlohmann/json.hpp>
#include <string>

namespace ev_charging::http
{
    namespace
    {
        // The codes joined for a message: "en, uk", or "none" for no code.
        //
        std::string code_list( const std::vector<std::string>& codes )
        {
            if ( codes.empty() )
            {
                return "none";
            }

            std::string text;
            for ( std::size_t place = 0; place < codes.size(); ++place )
            {
                text += place == 0 ? "" : ", ";
                text += codes[place];
            }

            return text;
        }

        // The list "allowed" of the body, which is required, each item a
        // code in quotes.
        //
        std::vector<std::string> allowed_field( const nlohmann::json& document )
        {
            const auto field = document.find( "allowed" );
            if ( field == document.end() )
            {
                throw BodyError( "The field allowed is required." );
            }

            const std::string wrong_type = "The field allowed must be a list of language codes in quotes.";
            if ( !field->is_array() )
            {
                throw BodyError( wrong_type );
            }

            std::vector<std::string> codes;
            for ( const nlohmann::json& item : *field )
            {
                if ( !item.is_string() )
                {
                    throw BodyError( wrong_type );
                }
                codes.push_back( item.get<std::string>() );
            }

            return codes;
        }

        // The text "default" of the body, which is required.
        //
        std::string default_field( const nlohmann::json& document )
        {
            const auto field = document.find( "default" );
            if ( field == document.end() )
            {
                throw BodyError( "The field default is required." );
            }
            if ( !field->is_string() )
            {
                throw BodyError( "The field default must be a language code in quotes." );
            }

            return field->get<std::string>();
        }
    }  // namespace

    Reply languages_reply( const application::Languages& languages )
    {
        // An ordered object keeps the fields in the order of the document
        // of the API.
        const nlohmann::ordered_json body = {
            { "available", languages.available },
            { "allowed", languages.setting.allowed },
            { "default", languages.setting.default_language } };

        Reply reply;
        reply.status = status_ok;
        reply.content_type = std::string( json_content_type );
        // Text that is not valid UTF-8 has each broken byte replaced by
        // U+FFFD, so the body is still valid JSON.
        reply.body = body.dump( -1, ' ', false, nlohmann::ordered_json::error_handler_t::replace );

        return reply;
    }

    domain::LanguageSetting read_languages_body( const std::string_view body )
    {
        // The bytes are checked as UTF-8 before the JSON is parsed, as for
        // every body of the service.
        if ( !domain::is_valid_utf8( body ) )
        {
            throw BodyError( "The body is not valid UTF-8." );
        }

        nlohmann::json document;
        try
        {
            document = nlohmann::json::parse( body );
        }
        catch ( const nlohmann::json::exception& )
        {
            throw BodyError( "The body is not valid JSON in UTF-8." );
        }

        if ( !document.is_object() )
        {
            throw BodyError( "The body must be a JSON object." );
        }

        domain::LanguageSetting setting;
        setting.allowed = allowed_field( document );
        setting.default_language = default_field( document );

        return setting;
    }

    Reply language_problem_reply(
        const domain::LanguageCheck& check,
        const std::vector<std::string>& available,
        const domain::LanguageSetting& setting )
    {
        using domain::LanguageProblem;

        std::string message;
        switch ( check.problem )
        {
            case LanguageProblem::nothing_allowed:
                message = "The field allowed must hold at least one language.";
                break;
            case LanguageProblem::allowed_not_available:
                message = "The field allowed holds " + check.language +
                          ", which has no translation file; the available languages are " + code_list( available ) +
                          ".";
                break;
            case LanguageProblem::allowed_twice:
                message = "The field allowed holds " + check.language + " more than once.";
                break;
            case LanguageProblem::default_not_allowed:
                message =
                    "The field default must be one of the languages of allowed: " + code_list( setting.allowed ) + ".";
                break;
            case LanguageProblem::none:
                message = "The languages break no rule.";
                break;
        }

        return error_reply( status_bad_request, "invalid_request", message );
    }
}  // namespace ev_charging::http
