#include "history.h"

#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <utility>

namespace
{
    std::string currentDateTime()
    {
        const std::time_t now = std::chrono::system_clock::to_time_t(
            std::chrono::system_clock::now());
        std::tm localTime{};
#ifdef _WIN32
        localtime_s(&localTime, &now);
#else
        localtime_r(&now, &localTime);
#endif
        std::ostringstream output;
        output << std::put_time(&localTime, "%Y-%m-%d %H:%M:%S");
        return output.str();
    }
}

History::History(std::filesystem::path path) : path_(std::move(path))
{
}

void History::setPath(std::filesystem::path path)
{
    std::lock_guard<std::mutex> lock(mutex_);
    path_ = std::move(path);
}

void History::log(const std::string& action,
                  const std::filesystem::path& source,
                  const std::filesystem::path& destination)
{
    std::lock_guard<std::mutex> lock(mutex_);
    std::ofstream output(path_, std::ios::app);
    if (!output)
    {
        std::cerr << "Could not write activity history to "
                  << path_.string() << ".\n";
        return;
    }

    output << currentDateTime() << " | " << action << " | "
           << source.string();
    if (!destination.empty())
    {
        output << " -> " << destination.string();
    }
    output << '\n';
    if (!output)
    {
        std::cerr << "Failed while writing activity history to "
                  << path_.string() << ".\n";
    }
}

void History::show(std::ostream& output) const
{
    std::lock_guard<std::mutex> lock(mutex_);
    std::ifstream input(path_);
    if (!input)
    {
        output << "No activity history is available yet.\n";
        return;
    }

    std::string line;
    bool hasEntries = false;
    while (std::getline(input, line))
    {
        output << line << '\n';
        hasEntries = true;
    }
    if (!input.eof())
    {
        std::cerr << "Failed while reading activity history from "
                  << path_.string() << ".\n";
    }
    if (!hasEntries)
    {
        output << "No successful actions have been recorded yet.\n";
    }
}
