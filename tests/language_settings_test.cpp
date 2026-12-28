// Tests the setting of the languages without a server: the rules of the
// domain for allowed and default, the setting of a start for the
// languages that have a file, and a change that breaks a rule, which
// keeps the setting before it.
//

#include "application/language_settings.h"
#include "domain/languages.h"

#include <gtest/gtest.h>
#include <string>
#include <utility>
#include <vector>

namespace
{
    using ev_charging::application::LanguageSettings;
    using ev_charging::domain::check_language_setting;
    using ev_charging::domain::LanguageCheck;
    using ev_charging::domain::LanguageProblem;
    using ev_charging::domain::LanguageSetting;
    using Codes = std::vector<std::string>;

    // The languages that have a file in the tests.
    //
    const Codes available = { "de", "en", "uk" };

    // The problem and the code of the check of the setting.
    //
    std::pair<LanguageProblem, std::string> problem_of( const Codes& allowed, const std::string& default_language )
    {
        const LanguageCheck check = check_language_setting( LanguageSetting{ allowed, default_language }, available );

        return { check.problem, check.language };
    }

    // A setting with available codes, none twice, and a default among
    // them keeps the rules; one language alone is enough.
    //
    TEST( LanguageRules, TakesASettingThatKeepsTheRules )
    {
        EXPECT_EQ( problem_of( { "en", "uk" }, "en" ), std::make_pair( LanguageProblem::none, std::string() ) );
        EXPECT_EQ( problem_of( { "uk", "de", "en" }, "de" ), std::make_pair( LanguageProblem::none, std::string() ) );
        EXPECT_EQ( problem_of( { "uk" }, "uk" ), std::make_pair( LanguageProblem::none, std::string() ) );
    }

    // Each rule that is broken is named with its code, the first wrong
    // code of allowed first.
    //
    TEST( LanguageRules, NamesTheFirstRuleThatIsBroken )
    {
        EXPECT_EQ( problem_of( {}, "en" ), std::make_pair( LanguageProblem::nothing_allowed, std::string() ) );
        EXPECT_EQ(
            problem_of( { "en", "fr", "xx" }, "en" ),
            std::make_pair( LanguageProblem::allowed_not_available, std::string( "fr" ) ) );
        EXPECT_EQ(
            problem_of( { "EN" }, "EN" ),
            std::make_pair( LanguageProblem::allowed_not_available, std::string( "EN" ) ) );
        EXPECT_EQ(
            problem_of( { "en", "uk", "en" }, "en" ),
            std::make_pair( LanguageProblem::allowed_twice, std::string( "en" ) ) );
        EXPECT_EQ(
            problem_of( { "uk", "uk", "fr" }, "uk" ),
            std::make_pair( LanguageProblem::allowed_twice, std::string( "uk" ) ) );
        EXPECT_EQ(
            problem_of( { "en" }, "uk" ), std::make_pair( LanguageProblem::default_not_allowed, std::string( "uk" ) ) );
        EXPECT_EQ( problem_of( { "en" }, "" ), std::make_pair( LanguageProblem::default_not_allowed, std::string() ) );
    }

    // A start allows en and uk with en as the default, without a language
    // that has no file.
    //
    TEST( LanguageSettings, StartsWithEnglishAndUkrainian )
    {
        const LanguageSettings settings( available );

        EXPECT_EQ( settings.languages().available, available );
        EXPECT_EQ( settings.languages().setting.allowed, ( Codes{ "en", "uk" } ) );
        EXPECT_EQ( settings.languages().setting.default_language, "en" );

        const LanguageSettings without_ukrainian( Codes{ "de", "en" } );
        EXPECT_EQ( without_ukrainian.languages().setting.allowed, ( Codes{ "en" } ) );
        EXPECT_EQ( without_ukrainian.languages().setting.default_language, "en" );
    }

    // Without English the default is the first allowed language, and
    // English when no language has a file.
    //
    TEST( LanguageSettings, StartsWithoutEnglish )
    {
        const LanguageSettings only_ukrainian( Codes{ "uk" } );
        EXPECT_EQ( only_ukrainian.languages().setting.allowed, ( Codes{ "uk" } ) );
        EXPECT_EQ( only_ukrainian.languages().setting.default_language, "uk" );

        const LanguageSettings none( Codes{} );
        EXPECT_TRUE( none.languages().available.empty() );
        EXPECT_TRUE( none.languages().setting.allowed.empty() );
        EXPECT_EQ( none.languages().setting.default_language, "en" );
    }

    // A change that keeps the rules is kept; one that breaks a rule gives
    // the rule and keeps the setting before it.
    //
    TEST( LanguageSettings, KeepsOnlyAChangeThatKeepsTheRules )
    {
        LanguageSettings settings( available );

        EXPECT_EQ( settings.change( LanguageSetting{ { "uk", "de" }, "uk" } ).problem, LanguageProblem::none );
        EXPECT_EQ( settings.languages().setting.allowed, ( Codes{ "uk", "de" } ) );
        EXPECT_EQ( settings.languages().setting.default_language, "uk" );

        EXPECT_EQ( settings.change( LanguageSetting{ { "en" }, "uk" } ).problem, LanguageProblem::default_not_allowed );
        EXPECT_EQ( settings.languages().setting.allowed, ( Codes{ "uk", "de" } ) );
        EXPECT_EQ( settings.languages().setting.default_language, "uk" );
    }
}  // namespace
