#pragma once

// The check of the administrator token, which every request to a /v1/
// route must carry in the header
//
//   Authorization: Bearer <token>
//
// A request without the header, with another scheme or with another token
// is refused with 401 and the error body of the service:
//
//   {"error":{"code":"unauthorized","message":"..."}}
//
// The token is compared in a time that depends only on the length of the
// expected token, never on where the first different character is, so the
// time of the answers does not let a client guess the token character by
// character. The token is never written to the log or to a reply.
//
// The reading of a scheme and the comparison in constant time serve the
// other checks of the header Authorization too, such as the check of the
// token of a station.
//

#include "http/replies.h"
#include "http/router.h"

#include <optional>
#include <string>
#include <string_view>

namespace ev_charging::http
{
    // The credentials after the scheme in the value of the header
    // Authorization: "Bearer abc" gives "abc" for the scheme "Bearer". The
    // scheme is compared in any case, and one or more spaces follow it.
    // Gives nothing for another scheme or when no credentials follow.
    //
    std::optional<std::string_view> credentials_of_scheme( std::string_view authorization, std::string_view scheme );

    // True when the given text is the expected text. Every character of
    // the expected text is compared, whatever the given text holds, and
    // the differences are gathered without a branch, so the time depends
    // only on the length of the expected text. Every check of a token or
    // a password uses it.
    //
    bool same_in_constant_time( std::string_view given, std::string_view expected );

    // True when the value of the header Authorization is the scheme
    // "Bearer", in any case, one or more spaces and exactly the expected
    // token. An empty expected token matches nothing.
    //
    bool bearer_token_matches( std::string_view authorization, std::string_view expected_token );

    // The reply to a request without the right token: 401 unauthorized with
    // the header WWW-Authenticate: Bearer, which tells the client the
    // scheme to use.
    //
    Reply unauthorized_reply();

    // The guard that lets a request go on only with the expected token in
    // the header Authorization, and refuses every other request with
    // unauthorized_reply.
    //
    Guard admin_token_guard( std::string expected_token );
}  // namespace ev_charging::http
