#include <catch2/catch_test_macros.hpp>
#include <farbot/RealtimeObject.hpp>
#include <farbot/fifo.hpp>

// Smoke tests: farbot is available to engine code and behaves as the engine relies on it.

TEST_CASE ("farbot RealtimeObject hands a value from the message thread to the audio thread", "[farbot]")
{
    farbot::RealtimeObject<int, farbot::RealtimeObjectOptions::nonRealtimeMutatable> value { 1 };

    {
        const farbot::RealtimeObject<int, farbot::RealtimeObjectOptions::nonRealtimeMutatable>::ScopedAccess<farbot::ThreadType::realtime> access (value);
        CHECK (*access == 1);
    }

    value.nonRealtimeReplace (2);

    const farbot::RealtimeObject<int, farbot::RealtimeObjectOptions::nonRealtimeMutatable>::ScopedAccess<farbot::ThreadType::realtime> access (value);
    CHECK (*access == 2);
}

TEST_CASE ("farbot single-producer single-consumer fifo keeps order and reports full and empty", "[farbot]")
{
    using Fifo = farbot::fifo<int,
                              farbot::fifo_options::concurrency::single,
                              farbot::fifo_options::concurrency::single,
                              farbot::fifo_options::full_empty_failure_mode::return_false_on_full_or_empty,
                              farbot::fifo_options::full_empty_failure_mode::return_false_on_full_or_empty>;
    Fifo fifo (2);

    CHECK (fifo.push (10));
    CHECK (fifo.push (20));
    CHECK_FALSE (fifo.push (30));

    int result = 0;
    CHECK (fifo.pop (result));
    CHECK (result == 10);
    CHECK (fifo.pop (result));
    CHECK (result == 20);
    CHECK_FALSE (fifo.pop (result));
}
