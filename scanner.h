#ifndef SMART_FOLDER_SCANNER_H
#define SMART_FOLDER_SCANNER_H

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

struct FileInfo
{
    std::filesystem::path path;
    std::string name;
    std::string extension;
    std::uintmax_t size = 0;
    std::filesystem::file_time_type modified;
};

std::string toLower(std::string value);
std::string formatBytes(std::uintmax_t bytes);
std::string formatFileTime(std::filesystem::file_time_type fileTime);
bool isIncompleteDownload(const std::filesystem::path& path);
std::vector<FileInfo> scanFiles(const std::filesystem::path& root);
std::vector<FileInfo> scanDirectFiles(const std::filesystem::path& root);

#endif