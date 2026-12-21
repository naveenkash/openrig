#include "engine/BackgroundLoader.h"

namespace openrig::engine {

BackgroundLoader::BackgroundLoader() : worker([this] { run(); }) {}

BackgroundLoader::~BackgroundLoader() { stop(); }

void BackgroundLoader::post(std::function<void()> job)
{
    {
        std::lock_guard lock(mutex);
        if (stopping)
            return;
        jobs.push_back(std::move(job));
    }
    wake.notify_one();
}

void BackgroundLoader::waitUntilIdle()
{
    std::unique_lock lock(mutex);
    idle.wait(lock, [this] { return stopping || (jobs.empty() && !busy); });
}

void BackgroundLoader::stop()
{
    {
        std::lock_guard lock(mutex);
        if (stopping && !worker.joinable())
            return;
        stopping = true;
        jobs.clear();
    }
    wake.notify_all();
    idle.notify_all();
    if (worker.joinable())
        worker.join();
}

void BackgroundLoader::run()
{
    juce::Thread::setCurrentThreadName("OpenRig loader");
    for (;;)
    {
        std::function<void()> job;
        {
            std::unique_lock lock(mutex);
            wake.wait(lock, [this] { return stopping || !jobs.empty(); });
            if (stopping)
                return;
            job = std::move(jobs.front());
            jobs.pop_front();
            busy = true;
        }
        try
        {
            job();
        }
        catch (...)
        {
            // Jobs report their own errors; never let one kill the worker.
        }
        {
            std::lock_guard lock(mutex);
            busy = false;
        }
        idle.notify_all();
    }
}

} // namespace openrig::engine
