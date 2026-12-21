#include <catch2/catch_test_macros.hpp>
#include <dc/engine/sfz/SfzParser.h>

using namespace dc::sfz;

TEST_CASE ("parse returns nothing for empty text", "[sfz][parser]")
{
    const auto result = parse ("");

    CHECK (result.sections.empty());
    CHECK (result.warnings.empty());
    CHECK_FALSE (result.error.has_value());
}

TEST_CASE ("parse reads headers and their opcodes with line numbers", "[sfz][parser]")
{
    const auto result = parse ("<group> lovel=1 hivel=64\n"
                               "<region> sample=kick.wav key=36\n");

    REQUIRE_FALSE (result.error.has_value());
    REQUIRE (result.sections.size() == 2);

    const auto& group = result.sections[0];
    CHECK (group.type == HeaderType::group);
    CHECK (group.location.line == 1);
    REQUIRE (group.opcodes.size() == 2);
    CHECK (group.opcodes[0].name == "lovel");
    CHECK (group.opcodes[0].value == "1");
    CHECK (group.opcodes[1].name == "hivel");
    CHECK (group.opcodes[1].value == "64");

    const auto& region = result.sections[1];
    CHECK (region.type == HeaderType::region);
    REQUIRE (region.opcodes.size() == 2);
    CHECK (region.opcodes[0].name == "sample");
    CHECK (region.opcodes[0].value == "kick.wav");
    CHECK (region.opcodes[0].location.line == 2);
    CHECK (region.opcodes[1].name == "key");
    CHECK (region.opcodes[1].value == "36");
}

TEST_CASE ("parse recognises all supported header types", "[sfz][parser]")
{
    const auto result = parse ("<control><global><master><group><region>");

    REQUIRE (result.sections.size() == 5);
    CHECK (result.sections[0].type == HeaderType::control);
    CHECK (result.sections[1].type == HeaderType::global);
    CHECK (result.sections[2].type == HeaderType::master);
    CHECK (result.sections[3].type == HeaderType::group);
    CHECK (result.sections[4].type == HeaderType::region);
    CHECK (result.warnings.empty());
}

TEST_CASE ("parse keeps spaces inside values and trims around them", "[sfz][parser]")
{
    const auto result = parse ("<region> sample=Kick Hard 01.wav   key=36   \n"
                               "<region>sample=samples\\Snare Center.flac\t\n");

    REQUIRE (result.sections.size() == 2);
    REQUIRE (result.sections[0].opcodes.size() == 2);
    CHECK (result.sections[0].opcodes[0].value == "Kick Hard 01.wav");
    CHECK (result.sections[0].opcodes[1].value == "36");
    REQUIRE (result.sections[1].opcodes.size() == 1);
    CHECK (result.sections[1].opcodes[0].value == "samples\\Snare Center.flac");
}

TEST_CASE ("parse handles several headers on one line", "[sfz][parser]")
{
    const auto result = parse ("<region>key=36<region> key=38");

    REQUIRE (result.sections.size() == 2);
    REQUIRE (result.sections[0].opcodes.size() == 1);
    CHECK (result.sections[0].opcodes[0].value == "36");
    REQUIRE (result.sections[1].opcodes.size() == 1);
    CHECK (result.sections[1].opcodes[0].value == "38");
}

TEST_CASE ("parse skips line and block comments and keeps line numbers", "[sfz][parser]")
{
    const auto result = parse ("// a kit\n"
                               "<region> key=36 // the kick\n"
                               "/* several\n"
                               "   lines <region> key=99 */ <region> key=38\n"
                               "<region> key=40 /* inline */ lovel=10\n");

    REQUIRE_FALSE (result.error.has_value());
    REQUIRE (result.sections.size() == 3);

    REQUIRE (result.sections[0].opcodes.size() == 1);
    CHECK (result.sections[0].opcodes[0].value == "36");
    CHECK (result.sections[0].location.line == 2);

    REQUIRE (result.sections[1].opcodes.size() == 1);
    CHECK (result.sections[1].opcodes[0].value == "38");
    CHECK (result.sections[1].location.line == 4);

    REQUIRE (result.sections[2].opcodes.size() == 2);
    CHECK (result.sections[2].opcodes[0].value == "40");
    CHECK (result.sections[2].opcodes[1].name == "lovel");
    CHECK (result.sections[2].location.line == 5);
}

TEST_CASE ("parse handles Windows line endings", "[sfz][parser]")
{
    const auto result = parse ("<region> sample=kick.wav\r\n<region> key=38\r\n");

    REQUIRE (result.sections.size() == 2);
    CHECK (result.sections[0].opcodes[0].value == "kick.wav");
    CHECK (result.sections[1].location.line == 2);
}

TEST_CASE ("parse keeps unsupported headers but warns about them", "[sfz][parser]")
{
    const auto result = parse ("<region> key=36\n"
                               "<curve> v000=0 v127=1\n");

    REQUIRE (result.sections.size() == 2);
    CHECK (result.sections[1].type == HeaderType::unsupported);
    CHECK (result.sections[1].name == "curve");
    REQUIRE (result.warnings.size() == 1);
    CHECK (result.warnings[0].location.line == 2);
    CHECK (result.warnings[0].message.find ("curve") != std::string::npos);
}

TEST_CASE ("parse warns about opcodes before the first header and ignores them", "[sfz][parser]")
{
    const auto result = parse ("key=36\n<region> key=38\n");

    REQUIRE (result.sections.size() == 1);
    REQUIRE (result.warnings.size() == 1);
    CHECK (result.warnings[0].location.line == 1);
}

TEST_CASE ("parse warns about text that is not an opcode and skips it", "[sfz][parser]")
{
    const auto result = parse ("<region> key=36\n"
                               "garbage\n"
                               "<region> key=38\n");

    REQUIRE_FALSE (result.error.has_value());
    REQUIRE (result.sections.size() == 2);
    REQUIRE (result.warnings.size() == 1);
    CHECK (result.warnings[0].location.line == 2);
}

TEST_CASE ("parse reports an error for an unterminated header", "[sfz][parser]")
{
    const auto result = parse ("<region> key=36\n<region key=38\n");

    REQUIRE (result.error.has_value());
    CHECK (result.error.value_or (Diagnostic {}).location.line == 2);
}

TEST_CASE ("parse reports an error for an unterminated block comment", "[sfz][parser]")
{
    const auto result = parse ("<region> key=36\n/* never closed\n<region> key=38\n");

    REQUIRE (result.error.has_value());
    CHECK (result.error.value_or (Diagnostic {}).location.line == 2);
}

TEST_CASE ("parse carries the file name into locations", "[sfz][parser]")
{
    const auto result = parse (splitLines ("<region> key=36\n<oops> a=1", "drums/kit.sfz"));

    REQUIRE (result.sections.size() == 2);
    CHECK (result.sections[0].location.file == "drums/kit.sfz");
    CHECK (result.sections[0].opcodes[0].location.file == "drums/kit.sfz");
    REQUIRE (result.warnings.size() == 1);
    CHECK (result.warnings[0].location.file == "drums/kit.sfz");
}
