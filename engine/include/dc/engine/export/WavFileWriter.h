#pragma once

#include <juce_audio_formats/juce_audio_formats.h>

#include <cstdint>
#include <memory>
#include <random>
#include <string>

namespace dc
{
    enum class WavBitDepth : std::uint8_t
    {
        int16, // with TPDF dither
        int24,
        float32
    };

    struct WavOptions
    {
        double sampleRate = 48000.0;
        WavBitDepth bitDepth = WavBitDepth::int24;
    };

    /** Writes a stereo WAV file. It writes into "<file>.part" and moves it into place in finish(),
        so a cancelled or failed export never leaves a half-written file behind: destroying the
        writer without finish() deletes the partial file. */
    class WavFileWriter
    {
    public:
        /** Opens the partial file; returns nullptr and sets `error` if that fails. */
        [[nodiscard]] static std::unique_ptr<WavFileWriter> create (const juce::File& file, WavOptions options, std::string& error);

        WavFileWriter (const WavFileWriter&) = delete;
        WavFileWriter& operator= (const WavFileWriter&) = delete;
        WavFileWriter (WavFileWriter&&) = delete;
        WavFileWriter& operator= (WavFileWriter&&) = delete;
        ~WavFileWriter();

        /** Appends the first numSamples of a stereo block; false if the disk refused them. */
        [[nodiscard]] bool write (const juce::AudioBuffer<float>& block, int numSamples);

        /** Completes the file and replaces `file` with it; false (and an error) if that fails. */
        [[nodiscard]] bool finish (std::string& error);

    private:
        WavFileWriter (juce::File target, juce::File partial, std::unique_ptr<juce::AudioFormatWriter> writer, WavBitDepth bitDepth);

        juce::File target;
        juce::File partial;
        std::unique_ptr<juce::AudioFormatWriter> writer;
        WavBitDepth bitDepth;
        juce::AudioBuffer<float> dithered;
        std::minstd_rand random; // seeded from the file name, so an export is reproducible
        bool finished = false;
    };
} // namespace dc
