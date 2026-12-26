#ifndef SMART_FOLDER_HISTORY_H
#define SMART_FOLDER_HISTORY_H

#include <filesystem>
#include <iosfwd>
#include <mutex>
#include <string>

class History
{
public:
    explicit History(std::filesystem::path path);
    void setPath(std::filesystem::path path);
    void log(const std::string& action,
             const std::filesystem::path& source,
             const std::filesystem::path& destination = {});
    void show(std::ostream& output) const;

private:
    std::filesystem::path path_;
    mutable std::mutex mutex_;
};

#endif
