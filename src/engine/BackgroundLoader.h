#pragma once

#include <juce_core/juce_core.h>

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>

namespace openrig::engine {

// One worker thread that runs loading jobs (models, IRs, resampling) in the
// order they were posted. Never used from the audio thread.
class BackgroundLoader
{
public:
    BackgroundLoader();
    ~BackgroundLoader();

    void post(std::function<void()> job);

    // Blocks until every job posted so far has finished. For tests and for
    // offline rendering only.
    void waitUntilIdle();

    // Stops the worker; pending jobs are dropped. Called before the objects
    // that jobs refer to are destroyed.
    void stop();

private:
    void run();

    std::mutex mutex;
    std::condition_variable wake;
    std::condition_variable idle;
    std::deque<std::function<void()>> jobs;
    bool busy = false;
    bool stopping = false;
    std::thread worker;
};

} // namespace openrig::engine
