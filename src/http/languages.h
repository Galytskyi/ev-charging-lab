#pragma once

// The HTTP side of GET and PUT /v1/languages: the reply with the
// languages of the service, the body of PUT read into a setting, and the
// reply to a setting that breaks a rule.
//
//   GET --> languages_reply --> 200 {"available":["en","uk"],
//                                    "allowed":["en","uk"],"default":"en"}
//
//   PUT {"allowed":["en"],"default":"en"}
//      |  read_languages_body: 400 invalid_request for a body that
//      |  cannot be read
//      v
//   application::LanguageSettings::change
//      |
//      v
//   200 the languages, as GET    400 invalid_request, the field named
//

#include "application/language_settings.h"
#include "domain/languages.h"
#include "http/replies.h"
#include "http/start_station.h"

#include <string>
#include <string_view>
#include <vector>

namespace ev_charging::http
{
    // The reply of GET /v1/languages, and of a PUT that is taken: 200 and
    // the languages:
    //
    //   {"available":["en","uk"],"allowed":["en","uk"],"default":"en"}
    //
    Reply languages_reply( const application::Languages& languages );

    // Reads the body of PUT /v1/languages: a JSON object in UTF-8 with the
    // list "allowed" of codes, each one text, and the text "default".
    // Other fields are not read. The codes are not checked here; the
    // rules are those of the domain. Throws BodyError when the body is not
    // valid UTF-8, not a JSON object, or a field is missing or of another
    // type.
    //
    domain::LanguageSetting read_languages_body( std::string_view body );

    // The reply to a setting that breaks a rule: 400 invalid_request with
    // a message that names the field and the code, for example
    // "The field default must be one of the languages of allowed: en.".
    // The available languages and the setting are those of the check.
    //
    Reply language_problem_reply(
        const domain::LanguageCheck& check,
        const std::vector<std::string>& available,
        const domain::LanguageSetting& setting );
}  // namespace ev_charging::http
