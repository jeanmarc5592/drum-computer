#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <dc/engine/sampler/Voice.h>

#include <vector>

using namespace dc;
using Catch::Approx;

namespace
{
    SampleData monoSample (const std::vector<float>& frames, double sampleRate = 1000.0)
    {
        SampleData data;
        data.sampleRate = sampleRate;
        data.audio.setSize (1, static_cast<int> (frames.size()));

        for (std::size_t i = 0; i < frames.size(); ++i)
            data.audio.setSample (0, static_cast<int> (i), frames[i]);

        return data;
    }

    SampleData constantSample (int length, float value = 1.0f)
    {
        return monoSample (std::vector<float> (static_cast<std::size_t> (length), value));
    }

    std::vector<float> channel (const juce::AudioBuffer<float>& buffer, int ch)
    {
        std::vector<float> out;
        out.reserve (static_cast<std::size_t> (buffer.getNumSamples()));

        for (int i = 0; i < buffer.getNumSamples(); ++i)
            out.push_back (buffer.getSample (ch, i));

        return out;
    }

    juce::AudioBuffer<float> silentBuffer (int numSamples)
    {
        juce::AudioBuffer<float> buffer (2, numSamples);
        buffer.clear();
        return buffer;
    }

    void checkApprox (const std::vector<float>& actual, const std::vector<float>& expected)
    {
        REQUIRE (actual.size() == expected.size());

        for (std::size_t i = 0; i < actual.size(); ++i)
        {
            INFO ("sample " << i);
            CHECK (actual[i] == Approx (expected[i]).margin (1e-6));
        }
    }

    Voice preparedVoice()
    {
        Voice voice;
        voice.prepare (1000.0); // 1 kHz output keeps release times in whole samples
        return voice;
    }
} // namespace

TEST_CASE ("Voice: an idle voice renders nothing", "[sampler][voice]")
{
    auto voice = preparedVoice();
    auto buffer = silentBuffer (4);

    voice.render (buffer, 0, 4);

    CHECK_FALSE (voice.isActive());
    checkApprox (channel (buffer, 0), { 0, 0, 0, 0 });
}

TEST_CASE ("Voice plays a mono sample on both channels and adds to the output", "[sampler][voice]")
{
    const auto sample = monoSample ({ 0.1f, 0.2f, 0.3f });
    auto voice = preparedVoice();
    auto buffer = silentBuffer (3);
    buffer.setSample (0, 0, 1.0f);

    voice.start ({ .sample = &sample, .playbackRate = 1.0, .gain = {}, .releaseSeconds = 0.001 });
    voice.render (buffer, 0, 3);

    checkApprox (channel (buffer, 0), { 1.1f, 0.2f, 0.3f });
    checkApprox (channel (buffer, 1), { 0.1f, 0.2f, 0.3f });
}

TEST_CASE ("Voice stops at the end of the sample", "[sampler][voice]")
{
    const auto sample = monoSample ({ 1, 2, 3, 4 });
    auto voice = preparedVoice();
    auto buffer = silentBuffer (8);

    voice.start ({ .sample = &sample, .playbackRate = 1.0, .gain = {}, .releaseSeconds = 0.001 });
    voice.render (buffer, 0, 8);

    checkApprox (channel (buffer, 0), { 1, 2, 3, 4, 0, 0, 0, 0 });
    CHECK_FALSE (voice.isActive());
}

TEST_CASE ("Voice interpolates linearly when playing slower", "[sampler][voice]")
{
    const auto sample = monoSample ({ 0, 1, 0, -1 });
    auto voice = preparedVoice();
    auto buffer = silentBuffer (10);

    voice.start ({ .sample = &sample, .playbackRate = 0.5, .gain = {}, .releaseSeconds = 0.001 });
    voice.render (buffer, 0, 10);

    checkApprox (channel (buffer, 0), { 0, 0.5f, 1, 0.5f, 0, -0.5f, -1, -0.5f, 0, 0 });
    CHECK_FALSE (voice.isActive());
}

TEST_CASE ("Voice skips frames when playing faster", "[sampler][voice]")
{
    const auto sample = monoSample ({ 0, 1, 2, 3, 4, 5, 6, 7 });
    auto voice = preparedVoice();
    auto buffer = silentBuffer (6);

    voice.start ({ .sample = &sample, .playbackRate = 2.0, .gain = {}, .releaseSeconds = 0.001 });
    voice.render (buffer, 0, 6);

    checkApprox (channel (buffer, 0), { 0, 2, 4, 6, 0, 0 });
}

TEST_CASE ("Voice applies the stereo gain", "[sampler][voice]")
{
    const auto sample = constantSample (2);
    auto voice = preparedVoice();
    auto buffer = silentBuffer (2);

    voice.start ({ .sample = &sample, .playbackRate = 1.0, .gain = { .left = 0.5f, .right = 2.0f }, .releaseSeconds = 0.001 });
    voice.render (buffer, 0, 2);

    checkApprox (channel (buffer, 0), { 0.5f, 0.5f });
    checkApprox (channel (buffer, 1), { 2.0f, 2.0f });
}

TEST_CASE ("Voice plays the channels of a stereo sample on their sides", "[sampler][voice]")
{
    SampleData sample;
    sample.sampleRate = 1000.0;
    sample.audio.setSize (2, 2);
    sample.audio.setSample (0, 0, 0.1f);
    sample.audio.setSample (0, 1, 0.2f);
    sample.audio.setSample (1, 0, -0.1f);
    sample.audio.setSample (1, 1, -0.2f);

    auto voice = preparedVoice();
    auto buffer = silentBuffer (2);

    voice.start ({ .sample = &sample, .playbackRate = 1.0, .gain = {}, .releaseSeconds = 0.001 });
    voice.render (buffer, 0, 2);

    checkApprox (channel (buffer, 0), { 0.1f, 0.2f });
    checkApprox (channel (buffer, 1), { -0.1f, -0.2f });
}

TEST_CASE ("Voice continues across blocks and honours the start sample", "[sampler][voice]")
{
    const auto sample = monoSample ({ 1, 2, 3, 4, 5 });
    auto voice = preparedVoice();
    auto first = silentBuffer (4);
    auto second = silentBuffer (4);

    voice.start ({ .sample = &sample, .playbackRate = 1.0, .gain = {}, .releaseSeconds = 0.001 });
    voice.render (first, 2, 2);
    voice.render (second, 0, 4);

    checkApprox (channel (first, 0), { 0, 0, 1, 2 });
    checkApprox (channel (second, 0), { 3, 4, 5, 0 });
}

TEST_CASE ("Voice fast release fades out over 5 ms", "[sampler][voice]")
{
    const auto sample = constantSample (100);
    auto voice = preparedVoice();
    auto buffer = silentBuffer (7);

    voice.start ({ .sample = &sample, .playbackRate = 1.0, .gain = {}, .releaseSeconds = 0.001 });
    voice.release (ReleaseMode::fast);
    CHECK (voice.isReleasing());
    voice.render (buffer, 0, 7);

    checkApprox (channel (buffer, 0), { 0.8f, 0.6f, 0.4f, 0.2f, 0, 0, 0 });
    CHECK_FALSE (voice.isActive());
}

TEST_CASE ("Voice normal release uses the release time", "[sampler][voice]")
{
    const auto sample = constantSample (100);
    auto voice = preparedVoice();
    auto buffer = silentBuffer (5);

    voice.start ({ .sample = &sample, .playbackRate = 1.0, .gain = {}, .releaseSeconds = 0.004 });
    voice.release (ReleaseMode::normal);
    voice.render (buffer, 0, 5);

    checkApprox (channel (buffer, 0), { 0.75f, 0.5f, 0.25f, 0, 0 });
    CHECK_FALSE (voice.isActive());
}

TEST_CASE ("Voice switches to the faster fade when released again", "[sampler][voice]")
{
    const auto sample = constantSample (100);
    auto voice = preparedVoice();
    auto first = silentBuffer (5);
    auto second = silentBuffer (6);

    voice.start ({ .sample = &sample, .playbackRate = 1.0, .gain = {}, .releaseSeconds = 0.010 });
    voice.release (ReleaseMode::normal);
    voice.render (first, 0, 5);
    checkApprox (channel (first, 0), { 0.9f, 0.8f, 0.7f, 0.6f, 0.5f });

    voice.release (ReleaseMode::fast);
    voice.render (second, 0, 6);
    checkApprox (channel (second, 0), { 0.4f, 0.3f, 0.2f, 0.1f, 0, 0 });

    // a slower release does not slow down a faster fade
    voice.start ({ .sample = &sample, .playbackRate = 1.0, .gain = {}, .releaseSeconds = 0.010 });
    voice.release (ReleaseMode::fast);
    voice.release (ReleaseMode::normal);
    auto third = silentBuffer (5);
    voice.render (third, 0, 5);
    checkApprox (channel (third, 0), { 0.8f, 0.6f, 0.4f, 0.2f, 0 });
}

TEST_CASE ("Voice with zero release time stops at once", "[sampler][voice]")
{
    const auto sample = constantSample (100);
    auto voice = preparedVoice();
    auto buffer = silentBuffer (2);

    voice.start ({ .sample = &sample, .playbackRate = 1.0, .gain = {}, .releaseSeconds = 0.0 });
    voice.release (ReleaseMode::normal);
    voice.render (buffer, 0, 2);

    CHECK_FALSE (voice.isActive());
    checkApprox (channel (buffer, 0), { 0, 0 });
}

TEST_CASE ("Voice restarts cleanly after being started again", "[sampler][voice]")
{
    const auto sample = monoSample ({ 1, 2 });
    auto voice = preparedVoice();

    voice.start ({ .sample = &sample, .playbackRate = 1.0, .gain = {}, .releaseSeconds = 0.001 });
    voice.release (ReleaseMode::fast);

    voice.start ({ .sample = &sample, .playbackRate = 1.0, .gain = {}, .releaseSeconds = 0.001 });
    CHECK_FALSE (voice.isReleasing());

    auto buffer = silentBuffer (2);
    voice.render (buffer, 0, 2);
    checkApprox (channel (buffer, 0), { 1, 2 });
}
