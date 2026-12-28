// Tests the rules of the place of a station: the latitude and the
// longitude are taken up to their edges and refused past them, NaN too;
// the address is optional, counted in characters and not in bytes, in
// Ukrainian, Russian and French and with an emoji, and may not hold a
// control character.
//

#include "domain/station_location.h"

#include <gtest/gtest.h>
#include <limits>
#include <string>

namespace
{
    using ev_charging::domain::check_location;
    using ev_charging::domain::has_control_character;
    using ev_charging::domain::LocationProblem;
    using ev_charging::domain::StationLocation;

    // The text repeated the number of times given.
    //
    std::string repeated( const std::string& text, const std::size_t times )
    {
        std::string result;
        for ( std::size_t index = 0; index < times; ++index )
        {
            result += text;
        }

        return result;
    }

    // A place in Kyiv with the address given.
    //
    StationLocation kyiv_with( const std::string& address )
    {
        return StationLocation{ 50.4501, 30.5234, address };
    }

    // A place without an address keeps the rules, and so do the edges of
    // both ranges.
    //
    TEST( StationLocation, TakesThePointUpToTheEdges )
    {
        EXPECT_EQ( check_location( { 50.4501, 30.5234, std::nullopt } ), LocationProblem::none );
        EXPECT_EQ( check_location( { -90.0, -180.0, std::nullopt } ), LocationProblem::none );
        EXPECT_EQ( check_location( { 90.0, 180.0, std::nullopt } ), LocationProblem::none );
        EXPECT_EQ( check_location( { 0.0, 0.0, std::nullopt } ), LocationProblem::none );
    }

    // A latitude or a longitude past its edge, and NaN, are refused; the
    // latitude is checked first.
    //
    TEST( StationLocation, RefusesAPointOutOfRange )
    {
        const double not_a_number = std::numeric_limits<double>::quiet_NaN();

        EXPECT_EQ( check_location( { 91.0, 30.0, std::nullopt } ), LocationProblem::latitude_out_of_range );
        EXPECT_EQ( check_location( { -90.0001, 30.0, std::nullopt } ), LocationProblem::latitude_out_of_range );
        EXPECT_EQ( check_location( { not_a_number, 30.0, std::nullopt } ), LocationProblem::latitude_out_of_range );
        EXPECT_EQ( check_location( { 50.0, 180.5, std::nullopt } ), LocationProblem::longitude_out_of_range );
        EXPECT_EQ( check_location( { 50.0, -181.0, std::nullopt } ), LocationProblem::longitude_out_of_range );
        EXPECT_EQ( check_location( { 50.0, not_a_number, std::nullopt } ), LocationProblem::longitude_out_of_range );
        EXPECT_EQ( check_location( { 91.0, 181.0, std::nullopt } ), LocationProblem::latitude_out_of_range );
    }

    // An address in any language, with an emoji, empty or of 200
    // characters is taken, though 200 Cyrillic letters are 400 bytes and
    // 200 emoji 800 bytes.
    //
    TEST( StationLocation, TakesAnAddressOfUpTo200CharactersInAnyLanguage )
    {
        EXPECT_EQ( check_location( kyiv_with( "вул. Хрещатик, 1, Київ" ) ), LocationProblem::none );
        EXPECT_EQ( check_location( kyiv_with( "Москва, Тверская улица, 1" ) ), LocationProblem::none );
        EXPECT_EQ( check_location( kyiv_with( "Borne à côté de l'église, Paris" ) ), LocationProblem::none );
        EXPECT_EQ( check_location( kyiv_with( "Київ Подъезд Crème 🔌" ) ), LocationProblem::none );
        EXPECT_EQ( check_location( kyiv_with( "" ) ), LocationProblem::none );
        EXPECT_EQ( check_location( kyiv_with( std::string( 200, 'a' ) ) ), LocationProblem::none );
        EXPECT_EQ( check_location( kyiv_with( repeated( "ж", 200 ) ) ), LocationProblem::none );
        EXPECT_EQ( check_location( kyiv_with( repeated( "🔌", 200 ) ) ), LocationProblem::none );
    }

    // An address of 201 characters is refused, in ASCII, in Cyrillic and
    // in emoji alike.
    //
    TEST( StationLocation, RefusesAnAddressOf201Characters )
    {
        EXPECT_EQ( check_location( kyiv_with( std::string( 201, 'a' ) ) ), LocationProblem::address_too_long );
        EXPECT_EQ( check_location( kyiv_with( repeated( "ж", 201 ) ) ), LocationProblem::address_too_long );
        EXPECT_EQ( check_location( kyiv_with( repeated( "🔌", 201 ) ) ), LocationProblem::address_too_long );
    }

    // An address that is not valid UTF-8, or that holds a control
    // character, is refused.
    //
    TEST( StationLocation, RefusesBrokenTextAndControlCharacters )
    {
        EXPECT_EQ( check_location( kyiv_with( "Київ\xFF" ) ), LocationProblem::address_not_utf8 );
        EXPECT_EQ( check_location( kyiv_with( "line\nbreak" ) ), LocationProblem::address_has_control );
        EXPECT_EQ( check_location( kyiv_with( "tab\there" ) ), LocationProblem::address_has_control );
        EXPECT_EQ( check_location( kyiv_with( std::string( "nul\0here", 8 ) ) ), LocationProblem::address_has_control );
        EXPECT_EQ( check_location( kyiv_with( "delete\x7F" ) ), LocationProblem::address_has_control );
        EXPECT_EQ( check_location( kyiv_with( "c1\xC2\x85" ) ), LocationProblem::address_has_control );
    }

    // The letters next to the control characters are not control
    // characters: a space, "~", U+00A0 and "é".
    //
    TEST( StationLocation, FindsOnlyControlCharacters )
    {
        EXPECT_FALSE( has_control_character( "a b~" ) );
        EXPECT_FALSE( has_control_character( "\xC2\xA0" ) );
        EXPECT_FALSE( has_control_character( "é" ) );
        EXPECT_TRUE( has_control_character( "\x1F" ) );
        EXPECT_TRUE( has_control_character( "\xC2\x9F" ) );
    }
}  // namespace
