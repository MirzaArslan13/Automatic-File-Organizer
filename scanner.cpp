#include "scanner.h"

#include <array>
#include <cctype>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace
{
    const std::array<const char*, 8> RelevantFolders = {
        "Images", "Videos", "Audios", "PDFs",
        "Documents", "Archives", "Archive", "Backup"};

    bool isRelevantFolder(const std::string& name)
    {
        const std::string normalized = toLower(name);
        for (const char* folder : RelevantFolders)
        {
            if (normalized == toLower(folder))
            {
                return true;
            }
        }
        return false;
    }

    void addFile(const std::filesystem::directory_entry& entry,
                 std::vector<FileInfo>& files)
    {
        std::error_code error;
        const auto status = entry.symlink_status(error);
        if (error)
        {
            std::cerr << "Cannot inspect " << entry.path().string()
                      << ": " << error.message() << '\n';
            return;
        }
        if (std::filesystem::is_symlink(status) ||
            !std::filesystem::is_regular_file(status))
        {
            return;
        }

        const std::string name = entry.path().filename().string();
        const std::string normalizedName = toLower(name);
        if (normalizedName == "history.txt" || normalizedName == ".gitkeep")
        {
            return;
        }

        const std::uintmax_t size = std::filesystem::file_size(entry.path(), error);
        if (error)
        {
            std::cerr << "Cannot read file size for " << entry.path().string()
                      << ": " << error.message() << '\n';
            return;
        }

        const auto modified = std::filesystem::last_write_time(entry.path(), error);
        if (error)
        {
            std::cerr << "Cannot read modification time for "
                      << entry.path().string() << ": " << error.message() << '\n';
            return;
        }

        files.push_back({entry.path(), name, toLower(entry.path().extension().string()),
                         size, modified});
    }

    void scanDirectory(const std::filesystem::path& folder,
                       std::vector<FileInfo>& files)
    {
        std::error_code error;
        std::filesystem::directory_iterator iterator(
            folder, std::filesystem::directory_options::none, error);
        if (error)
        {
            std::cerr << "Cannot scan " << folder.string() << ": "
                      << error.message() << '\n';
            return;
        }

        const std::filesystem::directory_iterator end;
        while (iterator != end)
        {
            addFile(*iterator, files);
            iterator.increment(error);
            if (error)
            {
                std::cerr << "Cannot continue scanning " << folder.string()
                          << ": " << error.message() << '\n';
                break;
            }
        }
    }

    bool validRoot(const std::filesystem::path& root)
    {
        std::error_code error;
        const auto status = std::filesystem::symlink_status(root, error);
        if (error || std::filesystem::is_symlink(status) ||
            !std::filesystem::is_directory(status))
        {
            std::cerr << "Folder is missing, inaccessible, or not a real directory: "
                      << root.string();
            if (error)
            {
                std::cerr << " (" << error.message() << ')';
            }
            std::cerr << '\n';
            return false;
        }
        return true;
    }
}

std::string toLower(std::string value)
{
    for (char& character : value)
    {
        character = static_cast<char>(
            std::tolower(static_cast<unsigned char>(character)));
    }
    return value;
}

std::string formatBytes(std::uintmax_t bytes)
{
    std::ostringstream output;
    if (bytes < 1024U * 1024U)
    {
        output << std::fixed << std::setprecision(2)
               << static_cast<double>(bytes) / 1024.0 << " KB";
    }
    else
    {
        output << std::fixed << std::setprecision(2)
               << static_cast<double>(bytes) / (1024.0 * 1024.0) << " MB";
    }
    return output.str();
}

std::string formatFileTime(std::filesystem::file_time_type fileTime)
{
    const auto systemTime = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
        fileTime - std::filesystem::file_time_type::clock::now() +
        std::chrono::system_clock::now());
    const std::time_t time = std::chrono::system_clock::to_time_t(systemTime);
    std::tm localTime{};
#ifdef _WIN32
    localtime_s(&localTime, &time);
#else
    localtime_r(&time, &localTime);
#endif
    std::ostringstream output;
    output << std::put_time(&localTime, "%Y-%m-%d %H:%M:%S");
    return output.str();
}

bool isIncompleteDownload(const std::filesystem::path& path)
{
    const std::string extension = toLower(path.extension().string());
    return extension == ".crdownload" || extension == ".part";
}

std::vector<FileInfo> scanDirectFiles(const std::filesystem::path& root)
{
    std::vector<FileInfo> files;
    if (validRoot(root))
    {
        scanDirectory(root, files);
    }
    return files;
}

std::vector<FileInfo> scanFiles(const std::filesystem::path& root)
{
    std::vector<FileInfo> files;
    if (!validRoot(root))
    {
        return files;
    }

    scanDirectory(root, files);
    std::error_code error;
    std::filesystem::directory_iterator iterator(
        root, std::filesystem::directory_options::none, error);
    if (error)
    {
        std::cerr << "Cannot inspect subfolders of " << root.string()
                  << ": " << error.message() << '\n';
        return files;
    }

    const std::filesystem::directory_iterator end;
    while (iterator != end)
    {
        const std::filesystem::directory_entry entry = *iterator;
        const auto status = entry.symlink_status(error);
        if (error)
        {
            std::cerr << "Cannot inspect " << entry.path().string()
                      << ": " << error.message() << '\n';
            error.clear();
        }
        else if (!std::filesystem::is_symlink(status) &&
                 std::filesystem::is_directory(status) &&
                 isRelevantFolder(entry.path().filename().string()))
        {
            scanDirectory(entry.path(), files);
        }

        iterator.increment(error);
        if (error)
        {
            std::cerr << "Cannot continue scanning " << root.string()
                      << ": " << error.message() << '\n';
            break;
        }
    }
    return files;
}