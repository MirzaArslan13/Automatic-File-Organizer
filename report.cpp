#include "report.h"

#include "organizer.h"
#include "scanner.h"

#include <cstdint>
#include <iostream>
#include <map>
#include <string>

void showStorageReport(const std::filesystem::path& root)
{
    struct Totals
    {
        std::size_t files = 0;
        std::uintmax_t bytes = 0;
    };

    std::map<std::string, Totals> categories;
    std::size_t totalFiles = 0;
    std::uintmax_t totalBytes = 0;
    for (const FileInfo& file : scanFiles(root))
    {
        std::string category = categoryForExtension(file.extension);
        const std::string parent = toLower(file.path.parent_path().filename().string());
        if (parent == "archive")
        {
            category = "Archive";
        }
        else if (parent == "backup")
        {
            category = "Backup";
        }
        else if (category == "Unknown" &&
                 parent != toLower(root.filename().string()))
        {
            category = file.path.parent_path().filename().string();
        }

        ++totalFiles;
        totalBytes += file.size;
        ++categories[category].files;
        categories[category].bytes += file.size;
    }

    std::cout << "\nStorage report for " << root.string() << "\n"
              << "Total files: " << totalFiles << '\n'
              << "Total storage: " << formatBytes(totalBytes) << "\n"
              << "By category:\n";
    if (categories.empty())
    {
        std::cout << "  No files found.\n";
        return;
    }
    for (const auto& entry : categories)
    {
        std::cout << "  " << entry.first << ": " << entry.second.files
                  << " file(s), " << formatBytes(entry.second.bytes) << '\n';
    }
}