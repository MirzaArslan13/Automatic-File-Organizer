#ifndef SMART_FOLDER_FILE_MANAGER_H
#define SMART_FOLDER_FILE_MANAGER_H

#include "history.h"
#include "scanner.h"

#include <filesystem>
#include <vector>

void manageOldFiles(const std::filesystem::path& root, History& history);
void cleanTemporaryFiles(const std::filesystem::path& root, History& history);
std::vector<std::vector<FileInfo>> findDuplicateGroups(
    const std::vector<FileInfo>& files);
void showDuplicates(const std::filesystem::path& root);

#endif