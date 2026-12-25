#include <catch2/catch_test_macros.hpp>
#include <dc/engine/bridge/BridgeMessages.h>

using namespace dc;
using namespace dc::bridge;

namespace
{
    juce::var emptyObject()
    {
        const juce::DynamicObject::Ptr object { new juce::DynamicObject() };
        return juce::var { object.get() };
    }
} // namespace

TEST_CASE ("parseProvideProjectStateArgs takes a request id and the UI's object", "[bridge][project]")
{
    const auto provided = parseProvideProjectStateArgs ({ juce::var (7), emptyObject() });
    REQUIRE (provided.has_value());
    CHECK (provided.value_or (ProvidedProjectState {}).requestId == 7);
    CHECK (provided.value_or (ProvidedProjectState {}).ui.getDynamicObject() != nullptr);

    CHECK (! parseProvideProjectStateArgs ({ juce::var (7) }).has_value());
    CHECK (! parseProvideProjectStateArgs ({ juce::var (1.5), emptyObject() }).has_value());
    CHECK (! parseProvideProjectStateArgs ({ juce::var (7), juce::var ("song") }).has_value());
}

TEST_CASE ("parseProjectDirtyArgs and parseProjectCommandArgs accept only their values", "[bridge][project]")
{
    CHECK (parseProjectDirtyArgs ({ juce::var (true) }) == std::optional<bool> { true });
    CHECK (parseProjectDirtyArgs ({ juce::var (false) }) == std::optional<bool> { false });
    CHECK (! parseProjectDirtyArgs ({ juce::var (1) }).has_value());

    CHECK (parseProjectCommandArgs ({ juce::var ("new") }) == ProjectCommand::newProject);
    CHECK (parseProjectCommandArgs ({ juce::var ("open") }) == ProjectCommand::open);
    CHECK (parseProjectCommandArgs ({ juce::var ("save") }) == ProjectCommand::save);
    CHECK (parseProjectCommandArgs ({ juce::var ("saveAs") }) == ProjectCommand::saveAs);
    CHECK (! parseProjectCommandArgs ({ juce::var ("quit") }).has_value());
    CHECK (! parseProjectCommandArgs ({}).has_value());
}

TEST_CASE ("The project events carry what the UI needs", "[bridge][project]")
{
    CHECK (static_cast<juce::int64> (projectStateRequestToVar (3)["requestId"]) == 3);
    CHECK (static_cast<juce::int64> (projectSavedToVar (4)["requestId"]) == 4);

    MixerSettings mixer;
    mixer.limiter = false;
    const auto loaded = projectLoadedToVar (emptyObject(), mixer, std::string ("/kits/kit.sfz"));
    CHECK (loaded["ui"].getDynamicObject() != nullptr);
    CHECK (! static_cast<bool> (loaded["mixer"]["limiter"]));
    CHECK (loaded["missingKit"] == juce::var ("/kits/kit.sfz"));
    CHECK (projectLoadedToVar (juce::var(), {}, std::nullopt)["missingKit"].isVoid());

    const auto info = projectInfoToVar ("Song", "/songs/Song.drumproj", true);
    CHECK (info["name"] == juce::var ("Song"));
    CHECK (info["path"] == juce::var ("/songs/Song.drumproj"));
    CHECK (static_cast<bool> (info["dirty"]));
}
