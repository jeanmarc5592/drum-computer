// The pad samples of MainComponent (docs/PLAN_M7.md): a single sample file on a pad replaces the
// kit's sound for that note, or plays without a kit. The loaded SFZ kit stays apart in baseKit;
// every change composes the kit that plays from it and the pad samples.

#include "BridgeReplies.h"
#include "MainComponent.h"

#include <dc/engine/sampler/ComposeKit.h>

#include <algorithm>
#include <utility>
#include <vector>

namespace dc::app
{
    namespace
    {
        constexpr const char* sampleFilePatterns = "*.wav;*.wave;*.aif;*.aiff;*.flac";
    } // namespace

    void MainComponent::handleChoosePadSample (const juce::Array<juce::var>& args, const Completion& complete)
    {
        const auto note = bridge::parsePadNoteArgs (args);

        if (! note.has_value())
        {
            complete (failure ("choosePadSample expects a note (0-127)"));
            return;
        }

        if (padSampleChooser != nullptr)
        {
            complete (failure ("a file dialog is already open"));
            return;
        }

        // Start where this pad's sample is, else next to another pad sample, else at the kit.
        auto startFolder = settings.kitFile().getParentDirectory();

        if (const auto slot = padSlots.find (*note); slot != padSlots.end())
            startFolder = slot->second.file.getParentDirectory();
        else if (! padSlots.empty())
            startFolder = padSlots.begin()->second.file.getParentDirectory();

        padSampleChooser = std::make_unique<juce::FileChooser> ("Choose a sample for the pad", startFolder, sampleFilePatterns);

        constexpr auto chooserFlags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
        padSampleChooser->launchAsync (chooserFlags, [this, complete, pad = *note] (const juce::FileChooser& chooser)
                                       {
            const auto file = chooser.getResult();
            const auto cancelled = file == juce::File();

            if (! cancelled)
                startLoadingPadSample (pad, file);

            complete (makeObject ({ { "ok", true }, { "cancelled", cancelled } }));
            padSampleChooser.reset(); });
    }

    void MainComponent::handleClearPadSample (const juce::Array<juce::var>& args, const Completion& complete)
    {
        const auto note = bridge::parsePadNoteArgs (args);

        if (! note.has_value())
        {
            complete (failure ("clearPadSample expects a note (0-127)"));
            return;
        }

        if (padSlots.erase (*note) > 0)
        {
            composeKitThatPlays();
            emitKitState();
        }

        complete (makeObject ({ { "ok", true } }));
    }

    void MainComponent::startLoadingPadSample (int note, const juce::File& file)
    {
        // The pad keeps playing its previous sample, if any, until the new one is read.
        auto& slot = padSlots[note];
        slot.file = file;
        slot.status = bridge::PadSampleStatus::loading;
        slot.error.clear();
        slot.job = nextPadJob++;
        sampleLoader.load (slot.job, file);
        emitKitState();
    }

    void MainComponent::padSampleLoaded (std::uint64_t job, SampleFileResult result)
    {
        // A result nobody waits for any more (the pad got another sample or none) is dropped.
        const auto slot = std::ranges::find_if (padSlots, [job] (const auto& entry)
                                                { return entry.second.job == job; });

        if (slot == padSlots.end())
            return;

        if (result.sample != nullptr)
        {
            slot->second.sample = std::move (result.sample);
            slot->second.status = bridge::PadSampleStatus::ready;
            slot->second.error.clear();
        }
        else
        {
            slot->second.sample = nullptr;
            slot->second.status = bridge::PadSampleStatus::error;
            slot->second.error = result.error.value_or ("the sample could not be read");
        }

        composeKitThatPlays();
        emitKitState();
    }

    void MainComponent::clearPadSamples()
    {
        padSlots.clear();
        composeKitThatPlays();
    }

    void MainComponent::composeKitThatPlays()
    {
        std::vector<PadSample> padSamples;

        for (const auto& [note, slot] : padSlots)
            if (slot.sample != nullptr)
                padSamples.push_back ({ .note = note, .name = slot.file.getFileName().toStdString(), .sample = slot.sample });

        auto kit = composeKit (baseKit.get(), padSamples);
        kitState.availableNotes = kit != nullptr ? bridge::availableNotes (*kit) : std::vector<int> {};
        engine.setKit (std::move (kit));
    }

    std::vector<bridge::PadSampleState> MainComponent::padSampleStates() const
    {
        std::vector<bridge::PadSampleState> states;
        states.reserve (padSlots.size());

        for (const auto& [note, slot] : padSlots)
            states.push_back ({ .note = note,
                                .name = slot.file.getFileNameWithoutExtension().toStdString(),
                                .status = slot.status,
                                .path = slot.file.getFullPathName().toStdString(),
                                .error = slot.error });

        return states;
    }
} // namespace dc::app
