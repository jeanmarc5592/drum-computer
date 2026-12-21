#include <catch2/catch_test_macros.hpp>
#include <dc/engine/bridge/BridgeMessages.h>

using namespace dc;
using namespace dc::bridge;

namespace
{
    juce::var object (std::initializer_list<std::pair<juce::Identifier, juce::var>> properties)
    {
        const juce::DynamicObject::Ptr result { new juce::DynamicObject() };
        for (const auto& [name, value] : properties)
            result->setProperty (name, value);
        return juce::var { result.get() };
    }

    juce::Array<juce::var> args (std::initializer_list<juce::var> values)
    {
        juce::Array<juce::var> result;
        for (const auto& value : values)
            result.add (value);
        return result;
    }
} // namespace

TEST_CASE ("parseGrooveIdArgs accepts exactly one valid id", "[bridge][library]")
{
    CHECK (parseGrooveIdArgs (args ({ "rock-verse-01" })) == std::optional<std::string> ("rock-verse-01"));
    CHECK_FALSE (parseGrooveIdArgs (args ({})).has_value());
    CHECK_FALSE (parseGrooveIdArgs (args ({ "a", "b" })).has_value());
    CHECK_FALSE (parseGrooveIdArgs (args ({ 42 })).has_value());
    CHECK_FALSE (parseGrooveIdArgs (args ({ "../etc" })).has_value());
    CHECK_FALSE (parseGrooveIdArgs (args ({ "" })).has_value());
}

TEST_CASE ("parseImportGroovesArgs accepts an object with style and part", "[bridge][library]")
{
    const auto request = parseImportGroovesArgs (args ({ object ({ { "style", "Metal" }, { "part", "Verse" } }) }));
    REQUIRE (request.has_value());
    CHECK (request.value_or (ImportRequest {}).style == "Metal");
    CHECK (request.value_or (ImportRequest {}).part == "Verse");

    CHECK_FALSE (parseImportGroovesArgs (args ({})).has_value());
    CHECK_FALSE (parseImportGroovesArgs (args ({ object ({ { "style", "Metal" } }) })).has_value());
    CHECK_FALSE (parseImportGroovesArgs (args ({ object ({ { "style", "Metal" }, { "part", 3 } }) })).has_value());
    CHECK_FALSE (parseImportGroovesArgs (args ({ object ({ { "style", "Metal" }, { "part", "Verse" }, { "extra", true } }) })).has_value());
    CHECK_FALSE (parseImportGroovesArgs (args ({ object ({ { "style", juce::String::repeatedString ("s", 201) }, { "part", "Verse" } }) })).has_value());
}

TEST_CASE ("parseRenameGrooveArgs accepts an object with a valid id and a name", "[bridge][library]")
{
    const auto request = parseRenameGrooveArgs (args ({ object ({ { "id", "user-verse" }, { "name", "Better verse" } }) }));
    REQUIRE (request.has_value());
    CHECK (request.value_or (RenameRequest {}).id == "user-verse");
    CHECK (request.value_or (RenameRequest {}).name == "Better verse");

    CHECK_FALSE (parseRenameGrooveArgs (args ({ object ({ { "id", "User Verse" }, { "name", "x" } }) })).has_value());
    CHECK_FALSE (parseRenameGrooveArgs (args ({ object ({ { "id", "user-verse" } }) })).has_value());
    CHECK_FALSE (parseRenameGrooveArgs (args ({ object ({ { "id", "user-verse" }, { "name", false } }) })).has_value());
}

TEST_CASE ("grooveLibraryToVar sends the entries without file and origin", "[bridge][library]")
{
    const LibraryEntry entry { .id = "rock-fill-01",
                               .name = "Rock fill 1",
                               .style = "Rock",
                               .part = "Fill",
                               .bpm = 128.0,
                               .timeSignature = { .numerator = 4, .denominator = 4 },
                               .bars = 1,
                               .source = "magenta",
                               .file = "midi/rock-fill-01.mid",
                               .origin = "groove/drummer1/x.mid" };

    const auto value = grooveLibraryToVar ({ entry }, { "My grooves: broken" });
    const auto* const grooves = value.getProperty ("grooves", {}).getArray();
    REQUIRE (grooves != nullptr);
    REQUIRE (grooves->size() == 1);

    const auto& sent = grooves->getReference (0);
    CHECK (sent.getProperty ("id", {}).toString() == "rock-fill-01");
    CHECK (sent.getProperty ("name", {}).toString() == "Rock fill 1");
    CHECK (sent.getProperty ("style", {}).toString() == "Rock");
    CHECK (sent.getProperty ("part", {}).toString() == "Fill");
    CHECK (static_cast<double> (sent.getProperty ("bpm", {})) == 128.0);
    CHECK (static_cast<int> (sent.getProperty ("timeSignature", {}).getProperty ("numerator", {})) == 4);
    CHECK (static_cast<int> (sent.getProperty ("bars", {})) == 1);
    CHECK (sent.getProperty ("source", {}).toString() == "magenta");
    CHECK_FALSE (sent.hasProperty ("file"));
    CHECK_FALSE (sent.hasProperty ("origin"));

    const auto* const problems = value.getProperty ("problems", {}).getArray();
    REQUIRE (problems != nullptr);
    CHECK (problems->size() == 1);
}

TEST_CASE ("libraryPreviewToVar sends the previewed id", "[bridge][library]")
{
    CHECK (libraryPreviewToVar ("blast").getProperty ("id", {}).toString() == "blast");
    CHECK (libraryPreviewToVar ("").getProperty ("id", {}).toString().isEmpty());
}
