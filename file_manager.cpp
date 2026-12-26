#include "file_manager.h"

#include "organizer.h"

#include <chrono>
#include <iostream>
#include <map>
#include <string>
#include <utility>

namespace
{
    bool askYesNo(const std::string& prompt)
    {
        while (true)
        {
            std::cout << prompt << " (y/n): ";
            std::string answer;
            if (!std::getline(std::cin, answer))
            {
                return false;
            }
            answer = toLower(answer);
            if (answer == "y" || answer == "yes")
            {
                return true;
            }
            if (answer == "n" || answer == "no")
            {
                return false;
            }
            std::cout << "Please enter y or n.\n";
        }
    }
}

void manageOldFiles(const std::filesystem::path& root, History& history)
{
    const std::vector<PlannedMove> plan = planOldFiles(root);
    if (plan.empty())
    {
        std::cout << "No files are older than 90 days outside Archive and Backup.\n";
        return;
    }

    std::cout << "Old-file move plan (the 365-day Backup rule is checked first):\n";
    printMovePlan(plan);
    if (askYesNo("Move these old files?"))
    {
        executeMoves(plan, history);
    }
    else
    {
        std::cout << "No files were moved.\n";
    }
}

void cleanTemporaryFiles(const std::filesystem::path& root, History& history)
{
    const std::vector<FileInfo> files = scanFiles(root);
    std::size_t candidates = 0;
    std::size_t deleted = 0;

    for (const FileInfo& file : files)
    {
        if (isIncompleteDownload(file.path))
        {
            continue;
        }
        if (file.extension != ".tmp" && file.extension != ".temp")
        {
            continue;
        }

        const std::chrono::duration<double> age =
            std::filesystem::file_time_type::clock::now() - file.modified;
        if (!isTemporaryFileOld(age))
        {
            continue;
        }

        ++candidates;
        std::cout << "Temporary file: " << file.path.string() << " ("
                  << formatBytes(file.size) << ", modified "
                  << formatFileTime(file.modified) << ")\n";
        if (!askYesNo("Delete this file?"))
        {
            continue;
        }

        std::error_code error;
        const auto status = std::filesystem::symlink_status(file.path, error);
        if (error || std::filesystem::is_symlink(status) ||
            !std::filesystem::is_regular_file(status))
        {
            std::cerr << "Refusing to delete a missing, non-regular, or symbolic-link file: "
                      << file.path.string();
            if (error)
            {
                std::cerr << " (" << error.message() << ')';
            }
            std::cerr << '\n';
            continue;
        }
        if (!std::filesystem::remove(file.path, error))
        {
            std::cerr << "Could not delete " << file.path.string();
            if (error)
            {
                std::cerr << ": " << error.message();
            }
            std::cerr << '\n';
            continue;
        }

        ++deleted;
        std::cout << "Deleted: " << file.path.string() << '\n';
        history.log("Temporary file deletion", file.path);
    }

    if (candidates == 0)
    {
        std::cout << "No .tmp or .temp files older than 30 days were found.\n";
    }
    else
    {
        std::cout << "Deleted " << deleted << " of "
                  << candidates << " confirmed file(s).\n";
    }
}

std::vector<std::vector<FileInfo>> findDuplicateGroups(
    const std::vector<FileInfo>& files)
{
    using DuplicateKey = std::pair<std::string, std::uintmax_t>;
    std::map<DuplicateKey, std::vector<FileInfo>> grouped;
    for (const FileInfo& file : files)
    {
        grouped[{toLower(file.name), file.size}].push_back(file);
    }

    std::vector<std::vector<FileInfo>> duplicates;
    for (auto& entry : grouped)
    {
        if (entry.second.size() > 1)
        {
            duplicates.push_back(std::move(entry.second));
        }
    }
    return duplicates;
}

void showDuplicates(const std::filesystem::path& root)
{
    const std::vector<std::vector<FileInfo>> duplicates =
        findDuplicateGroups(scanFiles(root));
    if (duplicates.empty())
    {
        std::cout << "No possible duplicates were found.\n";
        return;
    }

    std::cout << "Possible duplicates (same name and size; files were not changed):\n";
    for (const std::vector<FileInfo>& group : duplicates)
    {
        std::cout << "Group (" << formatBytes(group.front().size) << "):\n";
        for (const FileInfo& file : group)
        {
            std::cout << "  " << file.path.string() << '\n';
        }
    }
}