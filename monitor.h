#ifndef SMART_FOLDER_MONITOR_H
#define SMART_FOLDER_MONITOR_H

#include "history.h"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <map>
#include <mutex>
#include <thread>

class Monitor
{
public:
    Monitor(std::filesystem::path root, History& history,
            std::mutex& fileOperationMutex, std::mutex& outputMutex);
    ~Monitor();

    Monitor(const Monitor&) = delete;
    Monitor& operator=(const Monitor&) = delete;

    bool isRunning() const;
    void start();
    void stop();
    void setRoot(std::filesystem::path root);

private:
    struct Observation
    {
        std::uintmax_t size = 0;
        std::filesystem::file_time_type modified;
        unsigned int stableScans = 0;
    };

    void run();

    std::filesystem::path root_;
    History& history_;
    std::mutex& fileOperationMutex_;
    std::mutex& outputMutex_;
    std::atomic<bool> running_{false};
    std::atomic<bool> stopRequested_{false};
    std::thread worker_;
};

#endif
