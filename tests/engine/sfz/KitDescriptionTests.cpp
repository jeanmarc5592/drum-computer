#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <dc/engine/sfz/KitDescription.h>

#include <cmath>
#include <map>
#include <string>

using namespace dc::sfz;
using Catch::Approx;

namespace
{
    KitDescription resolveText (std::string_view text)
    {
        return resolveKit (parse (text));
    }

    FileReader readerFor (std::map<std::string, std::string> files)
    {
        return [files = std::move (files)] (const std::string& path) -> std::optional<std::string>
        {
            if (const auto it = files.find (path); it != files.end())
                return it->second;
            return std::nullopt;
        };
    }
} // namespace

TEST_CASE ("parseNoteNumber reads numbers and note names", "[sfz][kit]")
{
    CHECK (parseNoteNumber ("60") == 60);
    CHECK (parseNoteNumber ("0") == 0);
    CHECK (parseNoteNumber ("127") == 127);
    CHECK (parseNoteNumber ("c4") == 60);
    CHECK (parseNoteNumber ("C4") == 60);
    CHECK (parseNoteNumber ("c#4") == 61);
    CHECK (parseNoteNumber ("db4") == 61);
    CHECK (parseNoteNumber ("f#2") == 42);
    CHECK (parseNoteNumber ("c-1") == 0);
    CHECK (parseNoteNumber ("g9") == 127);

    CHECK_FALSE (parseNoteNumber ("").has_value());
    CHECK_FALSE (parseNoteNumber ("128").has_value());
    CHECK_FALSE (parseNoteNumber ("-1").has_value());
    CHECK_FALSE (parseNoteNumber ("g#9").has_value());
    CHECK_FALSE (parseNoteNumber ("h4").has_value());
    CHECK_FALSE (parseNoteNumber ("c").has_value());
    CHECK_FALSE (parseNoteNumber ("36x").has_value());
}

TEST_CASE ("resolveKit gives regions the SFZ defaults", "[sfz][kit]")
{
    const auto kit = resolveText ("<region> sample=kick.wav");

    REQUIRE_FALSE (kit.error.has_value());
    CHECK (kit.warnings.empty());
    REQUIRE (kit.regions.size() == 1);

    const auto& region = kit.regions[0];
    CHECK (region.sample == "kick.wav");
    CHECK (region.lokey == 0);
    CHECK (region.hikey == 127);
    CHECK (region.pitchKeycenter == 60);
    CHECK (region.pitchKeytrack == Approx (100.0f));
    CHECK (region.lovel == 1);
    CHECK (region.hivel == 127);
    CHECK (region.ampVeltrack == Approx (100.0f));
    CHECK (region.ampVelcurve.empty());
    CHECK (region.seqLength == 1);
    CHECK (region.seqPosition == 1);
    CHECK (region.lorand == Approx (0.0f));
    CHECK (region.hirand == Approx (1.0f));
    CHECK (region.group == 0);
    CHECK_FALSE (region.offBy.has_value());
    CHECK (region.offMode == OffMode::fast);
    CHECK (region.volume == Approx (0.0f));
    CHECK (region.pan == Approx (0.0f));
    CHECK (region.tune == Approx (0.0f));
    CHECK (region.transpose == 0);
    CHECK (region.ampegRelease == Approx (0.001f));
    CHECK (region.location.line == 1);
}

TEST_CASE ("resolveKit reads all supported opcodes", "[sfz][kit]")
{
    const auto kit = resolveText ("<region> sample=hat.wav lokey=c#2 hikey=44 pitch_keycenter=43 pitch_keytrack=0\n"
                                  "lovel=10 hivel=90 amp_veltrack=80 amp_velcurve_127=1 amp_velcurve_64=0.4\n"
                                  "seq_length=4 seq_position=2 lorand=0.25 hirand=0.5\n"
                                  "group=2 off_by=3 off_mode=normal\n"
                                  "volume=-6.5 pan=-30 tune=12 transpose=-2 ampeg_release=0.25\n");

    REQUIRE (kit.regions.size() == 1);
    CHECK (kit.warnings.empty());

    const auto& region = kit.regions[0];
    CHECK (region.lokey == 37);
    CHECK (region.hikey == 44);
    CHECK (region.pitchKeycenter == 43);
    CHECK (region.pitchKeytrack == Approx (0.0f));
    CHECK (region.lovel == 10);
    CHECK (region.hivel == 90);
    CHECK (region.ampVeltrack == Approx (80.0f));
    REQUIRE (region.ampVelcurve.size() == 2);
    CHECK (region.ampVelcurve[0].velocity == 64);
    CHECK (region.ampVelcurve[0].gain == Approx (0.4f));
    CHECK (region.ampVelcurve[1].velocity == 127);
    CHECK (region.ampVelcurve[1].gain == Approx (1.0f));
    CHECK (region.seqLength == 4);
    CHECK (region.seqPosition == 2);
    CHECK (region.lorand == Approx (0.25f));
    CHECK (region.hirand == Approx (0.5f));
    CHECK (region.group == 2);
    CHECK (region.offBy == 3);
    CHECK (region.offMode == OffMode::normal);
    CHECK (region.volume == Approx (-6.5f));
    CHECK (region.pan == Approx (-30.0f));
    CHECK (region.tune == Approx (12.0f));
    CHECK (region.transpose == -2);
    CHECK (region.ampegRelease == Approx (0.25f));
}

TEST_CASE ("resolveKit: key sets the key range and the pitch centre", "[sfz][kit]")
{
    const auto kit = resolveText ("<region> sample=a.wav key=36\n"
                                  "<region> sample=b.wav key=d2 hikey=40\n");

    REQUIRE (kit.regions.size() == 2);
    CHECK (kit.regions[0].lokey == 36);
    CHECK (kit.regions[0].hikey == 36);
    CHECK (kit.regions[0].pitchKeycenter == 36);
    CHECK (kit.regions[1].lokey == 38);
    CHECK (kit.regions[1].hikey == 40);
    CHECK (kit.regions[1].pitchKeycenter == 38);
}

TEST_CASE ("resolveKit inherits opcodes from global, master and group", "[sfz][kit]")
{
    const auto kit = resolveText ("<global> volume=-6\n"
                                  "<master> pan=10\n"
                                  "<group> lovel=64\n"
                                  "<region> sample=a.wav\n"
                                  "<region> sample=b.wav lovel=100 volume=0\n"
                                  "<group>\n"
                                  "<region> sample=c.wav\n"
                                  "<master>\n"
                                  "<region> sample=d.wav\n"
                                  "<global>\n"
                                  "<region> sample=e.wav\n");

    REQUIRE (kit.regions.size() == 5);

    CHECK (kit.regions[0].volume == Approx (-6.0f));
    CHECK (kit.regions[0].pan == Approx (10.0f));
    CHECK (kit.regions[0].lovel == 64);

    CHECK (kit.regions[1].volume == Approx (0.0f));
    CHECK (kit.regions[1].lovel == 100);

    // a new <group> drops the previous group's opcodes
    CHECK (kit.regions[2].lovel == 1);
    CHECK (kit.regions[2].pan == Approx (10.0f));

    // a new <master> drops master and group opcodes, global stays
    CHECK (kit.regions[3].pan == Approx (0.0f));
    CHECK (kit.regions[3].volume == Approx (-6.0f));

    // a new <global> drops everything below control
    CHECK (kit.regions[4].volume == Approx (0.0f));
}

TEST_CASE ("resolveKit applies default_path and normalises sample paths", "[sfz][kit]")
{
    const auto kit = resolveText ("<control> default_path=samples\\kick\\\n"
                                  "<region> sample=Hard 01.wav\n"
                                  "<region> sample=sub\\Soft 01.wav\n"
                                  "<control> default_path=snare/\n"
                                  "<region> sample=center.flac\n");

    REQUIRE (kit.regions.size() == 3);
    CHECK (kit.regions[0].sample == "samples/kick/Hard 01.wav");
    CHECK (kit.regions[1].sample == "samples/kick/sub/Soft 01.wav");
    CHECK (kit.regions[2].sample == "snare/center.flac");
}

TEST_CASE ("resolveKit warns once per unknown opcode name", "[sfz][kit]")
{
    const auto kit = resolveText ("<group> fil_type=lpf_2p\n"
                                  "<region> sample=a.wav fil_type=hpf_2p\n"
                                  "<region> sample=b.wav cutoff=500\n");

    REQUIRE (kit.regions.size() == 2);
    REQUIRE (kit.warnings.size() == 2);
    CHECK (kit.warnings[0].location.line == 1);
    CHECK (kit.warnings[0].message.find ("fil_type") != std::string::npos);
    CHECK (kit.warnings[1].location.line == 3);
    CHECK (kit.warnings[1].message.find ("cutoff") != std::string::npos);
}

TEST_CASE ("resolveKit warns about invalid values and keeps the previous value", "[sfz][kit]")
{
    const auto kit = resolveText ("<region> sample=a.wav key=abc volume=loud off_mode=slow\n");

    REQUIRE (kit.regions.size() == 1);
    CHECK (kit.warnings.size() == 3);
    CHECK (kit.regions[0].lokey == 0);
    CHECK (kit.regions[0].volume == Approx (0.0f));
    CHECK (kit.regions[0].offMode == OffMode::fast);
}

TEST_CASE ("resolveKit clamps out-of-range values with a warning", "[sfz][kit]")
{
    const auto kit = resolveText ("<region> sample=a.wav hivel=200 pan=150 seq_position=0\n");

    REQUIRE (kit.regions.size() == 1);
    CHECK (kit.warnings.size() == 3);
    CHECK (kit.regions[0].hivel == 127);
    CHECK (kit.regions[0].pan == Approx (100.0f));
    CHECK (kit.regions[0].seqPosition == 1);
}

TEST_CASE ("resolveKit skips regions without a sample", "[sfz][kit]")
{
    const auto kit = resolveText ("<region> key=36\n<region> sample=b.wav key=38\n");

    REQUIRE (kit.regions.size() == 1);
    CHECK (kit.regions[0].lokey == 38);
    REQUIRE (kit.warnings.size() == 1);
    CHECK (kit.warnings[0].location.line == 1);
}

TEST_CASE ("resolveKit ignores opcodes under unsupported headers without further warnings", "[sfz][kit]")
{
    const auto parsed = parse ("<region> sample=a.wav\n<curve> v000=0 v127=1\n<region> sample=b.wav\n");
    const auto kit = resolveKit (parsed);

    CHECK (kit.regions.size() == 2);
    CHECK (kit.warnings.empty());
}

TEST_CASE ("resolveKit reports an error when the kit has no regions", "[sfz][kit]")
{
    const auto kit = resolveText ("<control> default_path=samples/\n");

    REQUIRE (kit.error.has_value());
    CHECK (kit.regions.empty());
}

TEST_CASE ("readKitDescription runs the preprocessor, the parser and the resolver", "[sfz][kit]")
{
    const auto reader = readerFor ({ { "kick.sfz", "<region> sample=kick.wav key=$KICK unknown_op=1" } });

    const auto kit = readKitDescription ("#define $KICK 36\n#include \"kick.sfz\"\n#include \"missing.sfz\"\n", "kit.sfz", reader);

    REQUIRE_FALSE (kit.error.has_value());
    REQUIRE (kit.regions.size() == 1);
    CHECK (kit.regions[0].lokey == 36);
    CHECK (kit.regions[0].location.file == "kick.sfz");
    REQUIRE (kit.warnings.size() == 2);
    CHECK (kit.warnings[0].message.find ("missing.sfz") != std::string::npos);
    CHECK (kit.warnings[1].message.find ("unknown_op") != std::string::npos);
}

TEST_CASE ("readKitDescription passes on parse errors", "[sfz][kit]")
{
    const auto kit = readKitDescription ("<region sample=a.wav", "kit.sfz", readerFor ({}));

    REQUIRE (kit.error.has_value());
    CHECK (kit.error.value_or (Diagnostic {}).location.file == "kit.sfz");
}

TEST_CASE ("resolveKit skips regions that are not triggered by a note-on", "[sfz][kit]")
{
    const auto kit = resolveText ("<region> sample=a.wav trigger=attack\n"
                                  "<group> trigger=release\n"
                                  "<region> sample=b.wav\n"
                                  "<region> sample=c.wav\n"
                                  "<group>\n"
                                  "<region> sample=d.wav trigger=first\n"
                                  "<region> sample=e.wav trigger=sometimes\n");

    REQUIRE (kit.regions.size() == 2);
    CHECK (kit.regions[0].sample == "a.wav");
    CHECK (kit.regions[1].sample == "e.wav");
    REQUIRE (kit.warnings.size() == 2); // one note about skipped regions, one invalid value
    CHECK (kit.warnings[0].message.find ("skipped") != std::string::npos);
    CHECK (kit.warnings[1].location.line == 7);
}

TEST_CASE ("resolveKit plays controller-dependent regions with controllers at their default of 0", "[sfz][kit]")
{
    const auto kit = resolveText ("<group> locc4=0 hicc4=20\n"
                                  "<region> sample=closed.wav key=42\n"
                                  "<group> locc4=21 hicc4=127\n"
                                  "<region> sample=open.wav key=42\n"
                                  "<group>\n"
                                  "<region> sample=pedal.wav key=44 hicc64=63\n"
                                  "<region> sample=sustained.wav key=44 locc64=64\n");

    REQUIRE (kit.regions.size() == 2);
    CHECK (kit.regions[0].sample == "closed.wav");
    CHECK (kit.regions[1].sample == "pedal.wav");
    REQUIRE (kit.warnings.size() == 1);
    CHECK (kit.warnings[0].message.find ("controller") != std::string::npos);
}

TEST_CASE ("resolveKit warns about invalid controller conditions", "[sfz][kit]")
{
    const auto kit = resolveText ("<region> sample=a.wav locc4=abc hiccx=3\n");

    REQUIRE (kit.regions.size() == 1);
    CHECK (kit.warnings.size() == 2);
}

TEST_CASE ("resolveKit evaluates controller conditions with set_cc and set_hdcc defaults", "[sfz][kit]")
{
    const auto hihat = std::string ("<group> locc4=0 hicc4=20\n"
                                    "<region> sample=closed.wav key=42\n"
                                    "<group> locc4=21 hicc4=127\n"
                                    "<region> sample=open.wav key=42\n");

    const auto open = resolveText ("<control> set_cc4=100\n" + hihat);
    REQUIRE (open.regions.size() == 1);
    CHECK (open.regions[0].sample == "open.wav");

    const auto closed = resolveText ("<control> set_hdcc4=0.1\n" + hihat);
    REQUIRE (closed.regions.size() == 1);
    CHECK (closed.regions[0].sample == "closed.wav");
}

TEST_CASE ("resolveKit uses the MIDI defaults for volume and expression controllers", "[sfz][kit]")
{
    const auto kit = resolveText ("<region> sample=volume.wav locc7=100 hicc7=100\n"
                                  "<region> sample=expression.wav locc11=127\n"
                                  "<region> sample=other.wav locc1=1\n");

    REQUIRE (kit.regions.size() == 2);
    CHECK (kit.regions[0].sample == "volume.wav");
    CHECK (kit.regions[1].sample == "expression.wav");
}

TEST_CASE ("resolveKit reads amplitude in percent", "[sfz][kit]")
{
    const auto kit = resolveText ("<region> sample=a.wav\n<region> sample=b.wav amplitude=50\n");

    REQUIRE (kit.regions.size() == 2);
    CHECK (kit.regions[0].amplitude == Approx (100.0f));
    CHECK (kit.regions[1].amplitude == Approx (50.0f));
}

TEST_CASE ("resolveKit multiplies amplitude_oncc contributions at the controller defaults", "[sfz][kit]")
{
    const auto kit = resolveText ("<control> set_hdcc20=0.5\n"
                                  "<global> amplitude_oncc7=100 amplitude_curvecc7=4\n"
                                  "<region> sample=a.wav amplitude_oncc20=200\n"
                                  "<region> sample=b.wav amplitude_oncc21=100\n");

    REQUIRE (kit.regions.size() == 2);
    const auto volumeCurve = (100.0f / 127.0f) * (100.0f / 127.0f); // curve 4 is x², CC7 defaults to 100
    CHECK (kit.regions[0].amplitude == Approx (100.0f * volumeCurve * (2.0f * 0.5f)));
    CHECK (kit.regions[1].amplitude == Approx (0.0f)); // CC21 defaults to 0
    CHECK (kit.warnings.empty());
}

TEST_CASE ("resolveKit applies the built-in controller curves", "[sfz][kit]")
{
    const auto amplitudeWithCurve = [] (int curve)
    {
        const auto kit = resolveText ("<control> set_hdcc20=0.25\n<region> sample=a.wav amplitude_oncc20=100 amplitude_curvecc20=" + std::to_string (curve) + "\n");
        return kit.regions.empty() ? -1.0f : kit.regions[0].amplitude;
    };

    CHECK (amplitudeWithCurve (0) == Approx (25.0f));
    CHECK (amplitudeWithCurve (1) == Approx (-50.0f));
    CHECK (amplitudeWithCurve (2) == Approx (75.0f));
    CHECK (amplitudeWithCurve (3) == Approx (50.0f));
    CHECK (amplitudeWithCurve (4) == Approx (6.25f));
    CHECK (amplitudeWithCurve (5) == Approx (50.0f));
    CHECK (amplitudeWithCurve (6) == Approx (100.0f * std::sqrt (0.75f)));
}

TEST_CASE ("resolveKit adds pan_oncc contributions to pan and clamps the result", "[sfz][kit]")
{
    const auto kit = resolveText ("<control> set_hdcc31=0.75\n"
                                  "<group> pan_oncc31=100 pan_curvecc31=1\n"
                                  "<region> sample=a.wav pan=10\n"
                                  "<region> sample=b.wav pan=80\n");

    REQUIRE (kit.regions.size() == 2);
    CHECK (kit.regions[0].pan == Approx (60.0f));
    CHECK (kit.regions[1].pan == Approx (100.0f));
}

TEST_CASE ("resolveKit warns about custom controller curves", "[sfz][kit]")
{
    const auto kit = resolveText ("<region> sample=a.wav amplitude_oncc7=100 amplitude_curvecc7=9\n");

    REQUIRE (kit.regions.size() == 1);
    REQUIRE (kit.warnings.size() == 1);
    CHECK (kit.warnings[0].message.find ("amplitude_curvecc7") != std::string::npos);
}

TEST_CASE ("resolveKit accepts metadata and one-shot loop modes without warnings", "[sfz][kit]")
{
    const auto kit = resolveText ("<control> label_cc20=Kick label_cc21=Snare\n"
                                  "<global> loop_mode=one_shot\n"
                                  "<region> sample=a.wav loop_mode=no_loop\n");

    REQUIRE (kit.regions.size() == 1);
    CHECK (kit.warnings.empty());
}

TEST_CASE ("resolveKit warns about loop modes it cannot play", "[sfz][kit]")
{
    const auto kit = resolveText ("<region> sample=a.wav loop_mode=loop_continuous\n");

    REQUIRE (kit.regions.size() == 1);
    REQUIRE (kit.warnings.size() == 1);
    CHECK (kit.warnings[0].message.find ("loop_continuous") != std::string::npos);
}

TEST_CASE ("resolveKit warns once per family of numbered unknown opcodes", "[sfz][kit]")
{
    const auto kit = resolveText ("<control> set_cc30=1 set_cc31=2\n"
                                  "<region> sample=a.wav amplitude_smoothcc20=10 amplitude_smoothcc21=10 cutoff=500\n");

    REQUIRE (kit.regions.size() == 1);
    REQUIRE (kit.warnings.size() == 2);
    CHECK (kit.warnings[0].message.find ("amplitude_smoothcc20") != std::string::npos);
    CHECK (kit.warnings[1].message.find ("cutoff") != std::string::npos);
}

TEST_CASE ("resolveKit treats extended controllers as 0", "[sfz][kit]")
{
    // Kits use CC 130 (polyphonic aftertouch) to keep cymbal-grab regions from playing on notes.
    const auto kit = resolveText ("<region> sample=ride.wav key=51\n"
                                  "<region> sample=*silence key=51 locc130=127 hicc130=127\n");

    REQUIRE (kit.regions.size() == 1);
    CHECK (kit.regions[0].sample == "ride.wav");
    REQUIRE (kit.warnings.size() == 1);
    CHECK (kit.warnings[0].message.find ("controller") != std::string::npos);
}

TEST_CASE ("resolveKit keeps silent regions for chokes without the default path", "[sfz][kit]")
{
    const auto kit = resolveText ("<control> default_path=Samples/\n"
                                  "<region> sample=*silence key=44 group=1\n"
                                  "<region> sample=pedal.wav key=44\n");

    REQUIRE (kit.regions.size() == 2);
    CHECK (kit.regions[0].sample == "*silence");
    CHECK (kit.regions[1].sample == "Samples/pedal.wav");
    CHECK (kit.warnings.empty());
}

TEST_CASE ("resolveKit skips regions with other generated samples", "[sfz][kit]")
{
    const auto kit = resolveText ("<region> sample=*sine key=60\n<region> sample=*noise key=61\n<region> sample=a.wav key=36\n");

    REQUIRE (kit.regions.size() == 1);
    REQUIRE (kit.warnings.size() == 2);
    CHECK (kit.warnings[0].message.find ("*sine") != std::string::npos);
    CHECK (kit.warnings[1].message.find ("*noise") != std::string::npos);
}
