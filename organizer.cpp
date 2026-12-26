#include "organizer.h"

#include <chrono>
#include <initializer_list>
#include <iostream>

namespace
{
    bool matches(const std::string& extension,
                 std::initializer_list<const char*> extensions)
    {
        for (const char* candidate : extensions)
        {
            if (extension == candidate)
            {
                return true;
            }
        }
        return false;
    }

    bool isAgedFolder(const std::filesystem::path& path)
    {
        const std::string parent = toLower(path.parent_path().filename().string());
        return parent == "archive" || parent == "backup";
    }

    std::string pathKey(const std::filesystem::path& path)
    {
        return toLower(path.lexically_normal().string());
    }

    std::filesystem::path destinationFolderFor(
        const std::filesystem::path& root, const FileInfo& file)
    {
        if (isAgedFolder(file.path))
        {
            return {};
        }

        const std::chrono::duration<double> age =
            std::filesystem::file_time_type::clock::now() - file.modified;
        const AgeBucket bucket = classifyAge(age);
        if (bucket == AgeBucket::Backup)
        {
            return root / "Backup";
        }
        if (bucket == AgeBucket::Archive)
        {
            return root / "Archive";
        }

        const std::string category = categoryForExtension(file.extension);
        if (category == "Unknown" ||
            toLower(file.path.parent_path().filename().string()) == toLower(category))
        {
            return {};
        }
        return root / category;
    }

    std::vector<PlannedMove> buildPlan(const std::filesystem::path& root,
                                       bool onlyOldFiles)
    {
        const std::vector<FileInfo> files = scanFiles(root);
        std::vector<PlannedMove> plan;
        std::set<std::string> reservedPaths;

        for (const FileInfo& file : files)
        {
            if (isAgedFolder(file.path))
            {
                continue;
            }

            const std::chrono::duration<double> age =
                std::filesystem::file_time_type::clock::now() - file.modified;
            const AgeBucket bucket = classifyAge(age);
            if (onlyOldFiles && bucket == AgeBucket::Recent)
            {
                continue;
            }

            const std::filesystem::path destinationFolder =
                onlyOldFiles ? (bucket == AgeBucket::Backup
                                    ? root / "Backup"
                                    : root / "Archive")
                             : destinationFolderFor(root, file);
            if (destinationFolder.empty())
            {
                continue;
            }

            const std::string folderName = destinationFolder.filename().string();
            const std::string action =
                folderName == "Archive" || folderName == "Backup"
                    ? "Age-based move"
                    : "Organize";
            const std::filesystem::path destination = uniqueDestination(
                destinationFolder, file.path.filename().string(), reservedPaths);
            if (destination.empty())
            {
                continue;
            }
            plan.push_back({file.path, destination, action});
        }
        return plan;
    }

    bool ensureDestinationDirectory(const std::filesystem::path& directory)
    {
        std::error_code error;
        const auto status = std::filesystem::symlink_status(directory, error);
        if (!error && std::filesystem::exists(status))
        {
            if (std::filesystem::is_symlink(status) ||
                !std::filesystem::is_directory(status))
            {
                std::cerr << "Refusing to use a non-directory or symbolic-link destination: "
                          << directory.string() << '\n';
                return false;
            }
            return true;
        }
        if (error && error != std::errc::no_such_file_or_directory)
        {
            std::cerr << "Cannot inspect destination " << directory.string()
                      << ": " << error.message() << '\n';
            return false;
        }

        error.clear();
        if (!std::filesystem::create_directories(directory, error) && error)
        {
            std::cerr << "Cannot create destination " << directory.string()
                      << ": " << error.message() << '\n';
            return false;
        }
        const auto createdStatus = std::filesystem::symlink_status(directory, error);
        if (error || std::filesystem::is_symlink(createdStatus) ||
            !std::filesystem::is_directory(createdStatus))
        {
            std::cerr << "Destination is not a safe directory: "
                      << directory.string() << '\n';
            return false;
        }
        return true;
    }
}

AgeBucket classifyAge(std::chrono::duration<double> age)
{
    if (age > std::chrono::duration<double>(std::chrono::hours(365 * 24)))
    {
        return AgeBucket::Backup;
    }
    if (age > std::chrono::duration<double>(std::chrono::hours(90 * 24)))
    {
        return AgeBucket::Archive;
    }
    return AgeBucket::Recent;
}

bool isTemporaryFileOld(std::chrono::duration<double> age)
{
    return age > std::chrono::duration<double>(std::chrono::hours(30 * 24));
}

std::string categoryForExtension(const std::string& rawExtension)
{
    const std::string extension = toLower(rawExtension);
    if (matches(extension, {".jpg", ".jpeg", ".png", ".gif", ".webp"}))
    {
        return "Images";
    }
    if (matches(extension, {".mp4", ".avi", ".mkv", ".mov"}))
    {
        return "Videos";
    }
    if (matches(extension, {".mp3", ".wav", ".aac", ".flac"}))
    {
        return "Audios";
    }
    if (extension == ".pdf")
    {
        return "PDFs";
    }
    if (matches(extension, {".doc", ".docx", ".txt", ".pptx", ".xlsx"}))
    {
        return "Documents";
    }
    if (matches(extension, {".zip", ".rar", ".7z", ".tar", ".gz"}))
    {
        return "Archives";
    }
    return "Unknown";
}

std::filesystem::path uniqueDestination(
    const std::filesystem::path& destinationFolder,
    const std::string& filename,
    std::set<std::string>& reservedPaths)
{
    const std::filesystem::path original(filename);
    std::filesystem::path candidate = destinationFolder / original.filename();
    unsigned int suffix = 1;

    while (true)
    {
        std::error_code error;
        const bool exists = std::filesystem::exists(candidate, error);
        if (error)
        {
            std::cerr << "Cannot check destination " << candidate.string()
                      << ": " << error.message() << '\n';
            return {};
        }
        const std::string key = pathKey(candidate);
        if (!exists && reservedPaths.find(key) == reservedPaths.end())
        {
            reservedPaths.insert(key);
            return candidate;
        }

        const std::string extension = original.extension().string();
        const std::string stem = original.stem().string();
        candidate = destinationFolder /
                    (stem + " (" + std::to_string(suffix++) + ")" + extension);
    }
}

std::vector<PlannedMove> planOrganization(const std::filesystem::path& root)
{
    return buildPlan(root, false);
}

std::vector<PlannedMove> planOldFiles(const std::filesystem::path& root)
{
    return buildPlan(root, true);
}

PlannedMove planSingleFile(const std::filesystem::path& root,
                           const FileInfo& file)
{
    const std::filesystem::path folder = destinationFolderFor(root, file);
    if (folder.empty())
    {
        return {};
    }
    std::set<std::string> reserved;
    const std::string folderName = folder.filename().string();
    const std::filesystem::path destination =
        uniqueDestination(folder, file.path.filename().string(), reserved);
    if (destination.empty())
    {
        return {};
    }
    return {file.path,
            destination,
            folderName == "Archive" || folderName == "Backup"
                ? "Age-based move"
                : "Background organize"};
}

void printMovePlan(const std::vector<PlannedMove>& plan)
{
    if (plan.empty())
    {
        std::cout << "No files need to be moved.\n";
        return;
    }
    for (const PlannedMove& move : plan)
    {
        std::cout << move.source.string() << " -> "
                  << move.destination.string() << '\n';
    }
    std::cout << plan.size() << " planned move(s).\n";
}

bool executeMove(const PlannedMove& move, History& history)
{
    if (move.source.empty() || move.destination.empty())
    {
        return false;
    }
    if (!ensureDestinationDirectory(move.destination.parent_path()))
    {
        return false;
    }

    std::set<std::string> reserved;
    const std::filesystem::path destination = uniqueDestination(
        move.destination.parent_path(), move.destination.filename().string(), reserved);
    if (destination.empty())
    {
        return false;
    }

    std::error_code error;
    const auto sourceStatus = std::filesystem::symlink_status(move.source, error);
    if (error || std::filesystem::is_symlink(sourceStatus) ||
        !std::filesystem::is_regular_file(sourceStatus))
    {
        std::cerr << "Refusing to move a missing, non-regular, or symbolic-link file: "
                  << move.source.string();
        if (error)
        {
            std::cerr << " (" << error.message() << ')';
        }
        std::cerr << '\n';
        return false;
    }

    std::filesystem::copy_file(move.source, destination,
                               std::filesystem::copy_options::none, error);
    if (error)
    {
        std::cerr << "Could not safely copy " << move.source.string()
                  << " to " << destination.string() << ": "
                  << error.message() << '\n';
        return false;
    }

    if (!std::filesystem::remove(move.source, error))
    {
        std::cerr << "Copied the file but could not remove its source "
                  << move.source.string();
        if (error)
        {
            std::cerr << ": " << error.message();
        }
        std::cerr << '\n';
        return false;
    }

    std::cout << "Moved: " << move.source.string() << " -> "
              << destination.string() << '\n';
    history.log(move.action, move.source, destination);
    return true;
}

void executeMoves(const std::vector<PlannedMove>& plan, History& history)
{
    std::size_t successful = 0;
    for (const PlannedMove& move : plan)
    {
        if (executeMove(move, history))
        {
            ++successful;
        }
    }
    std::cout << "Completed " << successful << " of "
              << plan.size() << " move(s).\n";
}