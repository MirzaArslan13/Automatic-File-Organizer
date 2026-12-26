#include "monitor.h"

#include "organizer.h"
#include "scanner.h"

#include <chrono>
#include <iostream>
#include <set>
#include <string>
#include <thread>
#include <utility>

namespace
{
    std::string pathKey(const std::filesystem::path& path)
    {
        return toLower(path.lexically_normal().string());
    }
}

Monitor::Monitor(std::filesystem::path root, History& history,
                 std::mutex& fileOperationMutex, std::mutex& outputMutex)
    : root_(std::move(root)),
      history_(history),
      fileOperationMutex_(fileOperationMutex),
      outputMutex_(outputMutex)
{
}

Monitor::~Monitor()
{
    stop();
}

bool Monitor::isRunning() const
{
    return running_.load();
}

void Monitor::start()
{
    if (running_.exchange(true))
    {
        std::lock_guard<std::mutex> lock(outputMutex_);
        std::cout << "Background monitoring is already running.\n";
        return;
    }
    if (worker_.joinable())
    {
        worker_.join();
    }

    stopRequested_.store(false);
    worker_ = std::thread(&Monitor::run, this);
    std::lock_guard<std::mutex> lock(outputMutex_);
    std::cout << "Background monitoring started (checks every 5 seconds).\n";
}

void Monitor::stop()
{
    if (!running_.load())
    {
        if (worker_.joinable())
        {
            worker_.join();
        }
        return;
    }

    stopRequested_.store(true);
    if (worker_.joinable())
    {
        worker_.join();
    }
    running_.store(false);
    std::lock_guard<std::mutex> lock(outputMutex_);
    std::cout << "Background monitoring stopped.\n";
}

void Monitor::setRoot(std::filesystem::path root)
{
    if (running_.load())
    {
        std::cerr << "Stop monitoring before changing the monitored folder.\n";
        return;
    }
    root_ = std::move(root);
}

void Monitor::run()
{
    std::set<std::string> existingAtStart;
    {
        std::lock_guard<std::mutex> operationLock(fileOperationMutex_);
        for (const FileInfo& file : scanDirectFiles(root_))
        {
            existingAtStart.insert(pathKey(file.path));
        }
    }

    std::map<std::string, Observation> observations;
    while (!stopRequested_.load())
    {
        for (int tenth = 0; tenth < 50 && !stopRequested_.load(); ++tenth)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        if (stopRequested_.load())
        {
            break;
        }

        std::lock_guard<std::mutex> operationLock(fileOperationMutex_);
        const std::vector<FileInfo> files = scanDirectFiles(root_);
        std::set<std::string> present;
        for (const FileInfo& file : files)
        {
            const std::string key = pathKey(file.path);
            present.insert(key);
            if (existingAtStart.find(key) != existingAtStart.end() ||
                isIncompleteDownload(file.path))
            {
                continue;
            }

            auto observation = observations.find(key);
            if (observation == observations.end())
            {
                observations[key] = {file.size, file.modified, 1};
                continue;
            }
            if (observation->second.size != file.size ||
                observation->second.modified != file.modified)
            {
                observation->second = {file.size, file.modified, 1};
                continue;
            }
            if (++observation->second.stableScans < 2)
            {
                continue;
            }

            const PlannedMove move = planSingleFile(root_, file);
            if (move.source.empty())
            {
                observations.erase(observation);
                existingAtStart.insert(key);
                continue;
            }
            if (executeMove(move, history_))
            {
                existingAtStart.insert(key);
                observations.erase(observation);
                std::lock_guard<std::mutex> outputLock(outputMutex_);
                std::cout << "Background organizer processed a completed download.\n";
            }
        }

        for (auto observation = observations.begin(); observation != observations.end();)
        {
            if (present.find(observation->first) == present.end())
            {
                observation = observations.erase(observation);
            }
            else
            {
                ++observation;
            }
        }
    }
    running_.store(false);
}
