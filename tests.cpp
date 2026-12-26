#include "file_manager.h"
#include "organizer.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <string>
#include <vector>

namespace
{
    int failures = 0;

    void check(bool condition, const std::string& description)
    {
        if (!condition)
        {
            ++failures;
            std::cerr << "FAIL: " << description << '\n';
        }
        else
        {
            std::cout << "PASS: " << description << '\n';
        }
    }

    void createFile(const std::filesystem::path& path)
    {
        std::ofstream output(path);
        output << "test data";
    }
}

int main()
{
    using namespace std::chrono;
    check(!isTemporaryFileOld(hours(30 * 24)),
          "temporary file exactly 30 days old is not expired");
    check(isTemporaryFileOld(seconds(30 * 24 * 60 * 60 + 1)),
          "temporary file more than 30 days old is expired");
    check(classifyAge(hours(90 * 24)) == AgeBucket::Recent,
          "file exactly 90 days old remains recent");
    check(classifyAge(seconds(90 * 24 * 60 * 60 + 1)) == AgeBucket::Archive,
          "file more than 90 days old goes to Archive");
    check(classifyAge(hours(365 * 24)) == AgeBucket::Archive,
          "file exactly 365 days old goes to Archive");
    check(classifyAge(seconds(365 * 24 * 60 * 60 + 1)) == AgeBucket::Backup,
          "file more than 365 days old goes to Backup");

    const auto uniqueId = steady_clock::now().time_since_epoch().count();
    const std::filesystem::path temporaryRoot =
        std::filesystem::temp_directory_path() /
        ("smart_folder_tests_" + std::to_string(uniqueId));
    std::error_code error;
    std::filesystem::create_directories(temporaryRoot / "Images", error);
    if (error)
    {
        std::cerr << "Could not create test directory: " << error.message() << '\n';
        return 1;
    }

    std::vector<FileInfo> files = {
        {temporaryRoot / "photo.jpg", "Photo.JPG", ".jpg", 42, {}},
        {temporaryRoot / "Images" / "photo.jpg", "photo.jpg", ".jpg", 42, {}},
        {temporaryRoot / "other.jpg", "other.jpg", ".jpg", 42, {}}};
    const auto duplicates = findDuplicateGroups(files);
    check(duplicates.size() == 1 && duplicates.front().size() == 2,
          "duplicate finder groups case-insensitive matching names and sizes");

    createFile(temporaryRoot / ".gitkeep");
    const std::vector<FileInfo> scannedFiles = scanFiles(temporaryRoot);
    check(std::none_of(scannedFiles.begin(), scannedFiles.end(),
                       [](const FileInfo& file) { return file.name == ".gitkeep"; }),
          "sample-folder placeholder is excluded from file reports");

    createFile(temporaryRoot / "Images" / "report.txt");
    std::set<std::string> reserved;
    const auto first = uniqueDestination(temporaryRoot / "Images", "report.txt", reserved);
    const auto second = uniqueDestination(temporaryRoot / "Images", "report.txt", reserved);
    check(first.filename() == "report (1).txt" &&
              second.filename() == "report (2).txt",
          "filename collisions receive unique names without overwriting");

    const auto sourceCollision = temporaryRoot / "move_me.txt";
    const auto existingCollision = temporaryRoot / "Images" / "kept.txt";
    createFile(sourceCollision);
    {
        std::ofstream output(existingCollision);
        output << "preserve this destination";
    }
    History testHistory(temporaryRoot / "history.txt");
    check(executeMove({sourceCollision, existingCollision, "test move"}, testHistory),
          "move succeeds when the requested destination already exists");
    std::string preservedContent;
    {
        std::ifstream preserved(existingCollision);
        std::getline(preserved, preservedContent);
    }
    check(preservedContent == "preserve this destination" &&
              std::filesystem::exists(temporaryRoot / "Images" / "kept (1).txt"),
          "existing destination contents are preserved on collision");

    const auto recentPath = temporaryRoot / "recent.pdf";
    const auto archivePath = temporaryRoot / "age_90.pdf";
    const auto boundary365Path = temporaryRoot / "age_365.pdf";
    const auto backupPath = temporaryRoot / "age_366.pdf";
    createFile(recentPath);
    createFile(archivePath);
    createFile(boundary365Path);
    createFile(backupPath);
    const auto now = std::filesystem::file_time_type::clock::now();
    std::filesystem::last_write_time(recentPath, now - hours(90 * 24) + hours(1), error);
    std::filesystem::last_write_time(archivePath, now - hours(90 * 24) - hours(1), error);
    std::filesystem::last_write_time(boundary365Path,
                                     now - hours(365 * 24) + hours(1), error);
    std::filesystem::last_write_time(backupPath,
                                     now - hours(365 * 24) - hours(1), error);
    const auto plan = planOrganization(temporaryRoot);
    bool recentInPdfs = false;
    bool age90InArchive = false;
    bool age365InArchive = false;
    bool age366InBackup = false;
    for (const PlannedMove& move : plan)
    {
        const std::string source = move.source.filename().string();
        const std::string destination = move.destination.parent_path().filename().string();
        recentInPdfs = recentInPdfs || (source == "recent.pdf" && destination == "PDFs");
        age90InArchive = age90InArchive ||
                         (source == "age_90.pdf" && destination == "Archive");
        age365InArchive = age365InArchive ||
                          (source == "age_365.pdf" && destination == "Archive");
        age366InBackup = age366InBackup ||
                         (source == "age_366.pdf" && destination == "Backup");
    }
    check(recentInPdfs, "files within 90 days use their normal category");
    check(age90InArchive, "files older than 90 days route to Archive");
    check(age365InArchive, "files up to and including 365 days route to Archive");
    check(age366InBackup, "files older than 365 days route to Backup first");

    std::filesystem::remove_all(temporaryRoot, error);
    if (error)
    {
        std::cerr << "Could not clean the unique test directory: "
                  << error.message() << '\n';
        return 1;
    }
    if (failures != 0)
    {
        std::cerr << failures << " test(s) failed.\n";
        return 1;
    }
    std::cout << "All Smart Folder tests passed.\n";
    return 0;
}
