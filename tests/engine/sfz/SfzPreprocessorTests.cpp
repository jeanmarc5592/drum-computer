#include <catch2/catch_test_macros.hpp>
#include <dc/engine/sfz/SfzPreprocessor.h>

#include <map>

using namespace dc::sfz;

namespace
{
    /** A fake file system: path relative to the kit folder → file content. */
    FileReader readerFor (std::map<std::string, std::string> files)
    {
        return [files = std::move (files)] (const std::string& path) -> std::optional<std::string>
        {
            if (const auto it = files.find (path); it != files.end())
                return it->second;
            return std::nullopt;
        };
    }

    std::vector<std::string> texts (const PreprocessResult& result)
    {
        std::vector<std::string> out;
        out.reserve (result.lines.size());
        for (const auto& line : result.lines)
            out.push_back (line.text);
        return out;
    }
} // namespace

TEST_CASE ("preprocess passes plain lines through with their locations", "[sfz][preprocessor]")
{
    const auto result = preprocess ("<region> key=36\n<region> key=38", "kit.sfz", readerFor ({}));

    REQUIRE_FALSE (result.error.has_value());
    CHECK (texts (result) == std::vector<std::string> { "<region> key=36", "<region> key=38" });
    CHECK (result.lines[1].location.file == "kit.sfz");
    CHECK (result.lines[1].location.line == 2);
}

TEST_CASE ("preprocess replaces defined variables on later lines", "[sfz][preprocessor]")
{
    const auto result = preprocess ("#define $KICK 36\n"
                                    "  #define $KICKVOL -3.5   \n"
                                    "<region> key=$KICK volume=$KICKVOL\n",
                                    "kit.sfz",
                                    readerFor ({}));

    REQUIRE_FALSE (result.error.has_value());
    CHECK (texts (result) == std::vector<std::string> { "", "", "<region> key=36 volume=-3.5" });
}

TEST_CASE ("preprocess prefers the longest variable name", "[sfz][preprocessor]")
{
    const auto result = preprocess ("#define $A 1\n#define $AB 2\n<region> lovel=$AB hivel=$A\n", "kit.sfz", readerFor ({}));

    CHECK (result.lines.back().text == "<region> lovel=2 hivel=1");
}

TEST_CASE ("preprocess inserts included files relative to the kit folder", "[sfz][preprocessor]")
{
    const auto reader = readerFor ({
        { "programs/kick.sfz", "<region> sample=kick.wav\n#include \"programs/common.sfz\"" },
        { "programs/common.sfz", "<region> key=$NOTE" },
    });

    const auto result = preprocess ("#define $NOTE 38\n"
                                    "#include \"programs\\kick.sfz\"\n"
                                    "<region> key=40\n",
                                    "kit.sfz",
                                    reader);

    REQUIRE_FALSE (result.error.has_value());
    CHECK (result.warnings.empty());
    CHECK (texts (result) == std::vector<std::string> { "", "", "<region> sample=kick.wav", "", "<region> key=38", "<region> key=40" });
    CHECK (result.lines[2].location.file == "programs/kick.sfz");
    CHECK (result.lines[2].location.line == 1);
    CHECK (result.lines[4].location.file == "programs/common.sfz");
    CHECK (result.lines[5].location.file == "kit.sfz");
    CHECK (result.lines[5].location.line == 3);
}

TEST_CASE ("preprocess makes defines from included files visible afterwards", "[sfz][preprocessor]")
{
    const auto result = preprocess ("#include \"defs.sfz\"\n<region> key=$SNARE\n", "kit.sfz", readerFor ({ { "defs.sfz", "#define $SNARE 38" } }));

    CHECK (result.lines.back().text == "<region> key=38");
}

TEST_CASE ("preprocess warns about a missing include and continues", "[sfz][preprocessor]")
{
    const auto result = preprocess ("#include \"missing.sfz\"\n<region> key=36\n", "kit.sfz", readerFor ({}));

    REQUIRE_FALSE (result.error.has_value());
    REQUIRE (result.warnings.size() == 1);
    CHECK (result.warnings[0].location.line == 1);
    CHECK (result.warnings[0].message.find ("missing.sfz") != std::string::npos);
    CHECK (result.lines.back().text == "<region> key=36");
}

TEST_CASE ("preprocess stops include cycles with an error", "[sfz][preprocessor]")
{
    const auto reader = readerFor ({ { "a.sfz", "#include \"b.sfz\"" }, { "b.sfz", "#include \"a.sfz\"" } });

    const auto result = preprocess ("#include \"a.sfz\"", "kit.sfz", reader);

    REQUIRE (result.error.has_value());
    CHECK (result.error.value_or (Diagnostic {}).message.find ("include") != std::string::npos);
}

TEST_CASE ("preprocess warns about malformed and unknown directives", "[sfz][preprocessor]")
{
    const auto result = preprocess ("#include missing-quotes.sfz\n"
                                    "#define NODOLLAR 1\n"
                                    "#pragma once\n"
                                    "<region> key=36\n",
                                    "kit.sfz",
                                    readerFor ({}));

    REQUIRE_FALSE (result.error.has_value());
    REQUIRE (result.warnings.size() == 3);
    CHECK (result.warnings[0].location.line == 1);
    CHECK (result.warnings[1].location.line == 2);
    CHECK (result.warnings[2].location.line == 3);
    CHECK (result.lines.back().text == "<region> key=36");
}

TEST_CASE ("preprocess handles an include after a header on the same line", "[sfz][preprocessor]")
{
    const auto result = preprocess ("<group> #include \"region.sfz\"\n<region> key=40\n", "kit.sfz", readerFor ({ { "region.sfz", "<region> key=38" } }));

    REQUIRE_FALSE (result.error.has_value());
    CHECK (result.warnings.empty());
    CHECK (texts (result) == std::vector<std::string> { "<group> ", "<region> key=38", "<region> key=40" });
    CHECK (result.lines[0].location.line == 1);
    CHECK (result.lines[1].location.file == "region.sfz");
}

TEST_CASE ("preprocess handles several includes on one line, in order", "[sfz][preprocessor]")
{
    const auto reader = readerFor ({ { "a.sfz", "<global> volume=-3" }, { "b.sfz", "<region> key=36" } });

    const auto result = preprocess ("#include \"a.sfz\" #include \"b.sfz\"\n", "kit.sfz", reader);

    REQUIRE_FALSE (result.error.has_value());
    CHECK (result.warnings.empty());
    CHECK (texts (result) == std::vector<std::string> { "", "<global> volume=-3", "<region> key=36" });
    CHECK (result.lines[2].location.file == "b.sfz");
}

TEST_CASE ("preprocess keeps the text after an include on the same line", "[sfz][preprocessor]")
{
    const auto result = preprocess ("#define $KEY 36\n<group> #include \"g.sfz\" <region> key=$KEY\n", "kit.sfz", readerFor ({ { "g.sfz", "volume=-6" } }));

    CHECK (texts (result) == std::vector<std::string> { "", "<group> ", "volume=-6", " <region> key=36" });
    CHECK (result.lines[3].location.file == "kit.sfz");
    CHECK (result.lines[3].location.line == 2);
}

TEST_CASE ("preprocess ignores directives inside comments and '#' inside other text", "[sfz][preprocessor]")
{
    const auto result = preprocess ("<region> key=36 // #include \"missing.sfz\"\n"
                                    "<region> sample=snare#1.wav\n",
                                    "kit.sfz",
                                    readerFor ({}));

    CHECK (result.warnings.empty());
    CHECK (texts (result) == std::vector<std::string> { "<region> key=36 // #include \"missing.sfz\"", "<region> sample=snare#1.wav" });
}

TEST_CASE ("preprocess takes a single word as the value of a define, as ARIA and sfizz do", "[sfz][preprocessor]")
{
    const auto result = preprocess ("#define $LO 1        #define $HI 25\n<region> lovel=$LO hivel=$HI\n", "kit.sfz", readerFor ({}));

    CHECK (result.warnings.empty());
    CHECK (result.lines.back().text == "<region> lovel=1 hivel=25");
}
