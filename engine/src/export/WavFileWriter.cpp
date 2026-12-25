#include <dc/engine/export/WavFileWriter.h>

#include <functional>
#include <utility>

namespace dc
{
    std::unique_ptr<WavFileWriter> WavFileWriter::create (const juce::File& file, WavOptions options, std::string& error)
    {
        const auto partial = file.getSiblingFile (file.getFileName() + ".part");
        partial.deleteFile();
        std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (partial);

        if (const auto* const fileStream = dynamic_cast<juce::FileOutputStream*> (stream.get()); fileStream == nullptr || fileStream->failedToOpen())
        {
            error = "could not write " + file.getFullPathName().toStdString();
            return nullptr;
        }

        const auto isFloat = options.bitDepth == WavBitDepth::float32;
        const auto bits = options.bitDepth == WavBitDepth::int16 ? 16 : (options.bitDepth == WavBitDepth::int24 ? 24 : 32);
        const auto writerOptions = juce::AudioFormatWriterOptions {}
                                       .withSampleRate (options.sampleRate)
                                       .withNumChannels (2)
                                       .withBitsPerSample (bits)
                                       .withSampleFormat (isFloat ? juce::AudioFormatWriterOptions::SampleFormat::floatingPoint
                                                                  : juce::AudioFormatWriterOptions::SampleFormat::integral);
        juce::WavAudioFormat wav;
        auto writer = wav.createWriterFor (stream, writerOptions);

        if (writer == nullptr)
        {
            partial.deleteFile();
            error = "could not write a WAV file with these settings";
            return nullptr;
        }

        return std::unique_ptr<WavFileWriter> (new WavFileWriter (file, partial, std::move (writer), options.bitDepth));
    }

    WavFileWriter::WavFileWriter (juce::File targetFile, juce::File partialFile, std::unique_ptr<juce::AudioFormatWriter> audioWriter, WavBitDepth depth)
        : target (std::move (targetFile)), partial (std::move (partialFile)), writer (std::move (audioWriter)), bitDepth (depth), random (static_cast<std::minstd_rand::result_type> (std::hash<std::string> {}(target.getFileName().toStdString())))
    {
    }

    WavFileWriter::~WavFileWriter()
    {
        writer.reset();

        if (! finished)
            partial.deleteFile();
    }

    bool WavFileWriter::write (const juce::AudioBuffer<float>& block, int numSamples)
    {
        if (writer == nullptr || numSamples <= 0)
            return numSamples == 0;

        if (bitDepth != WavBitDepth::int16)
            return writer->writeFromAudioSampleBuffer (block, 0, numSamples);

        // TPDF dither: the difference of two uniform values, one least significant bit wide each.
        constexpr auto lsb = 1.0f / 32768.0f;
        constexpr auto range = static_cast<float> (std::minstd_rand::max() - std::minstd_rand::min());
        dithered.setSize (2, numSamples, false, false, true);

        for (int channel = 0; channel < 2; ++channel)
            for (int i = 0; i < numSamples; ++i)
            {
                const auto a = static_cast<float> (random() - std::minstd_rand::min()) / range;
                const auto b = static_cast<float> (random() - std::minstd_rand::min()) / range;
                dithered.setSample (channel, i, block.getSample (std::min (channel, block.getNumChannels() - 1), i) + ((a - b) * lsb));
            }

        return writer->writeFromAudioSampleBuffer (dithered, 0, numSamples);
    }

    bool WavFileWriter::finish (std::string& error)
    {
        if (writer == nullptr || ! writer->flush())
        {
            error = "could not write " + target.getFullPathName().toStdString();
            return false;
        }

        writer.reset(); // closes the file and completes its header

        if (! partial.moveFileTo (target))
        {
            error = "could not replace " + target.getFullPathName().toStdString();
            return false;
        }

        finished = true;
        return true;
    }
} // namespace dc
