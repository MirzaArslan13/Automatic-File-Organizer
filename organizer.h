#ifndef SMART_FOLDER_ORGANIZER_H
#define SMART_FOLDER_ORGANIZER_H

#include "history.h"
#include "scanner.h"

#include <chrono>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

enum class AgeBucket
{
    Recent,
    Archive,
    Backup
};

struct PlannedMove
{
    std::filesystem::path source;
    std::filesystem::path destination;
    std::string action;
};

AgeBucket classifyAge(std::chrono::duration<double> age);
bool isTemporaryFileOld(std::chrono::duration<double> age);
std::string categoryForExtension(const std::string& extension);
std::filesystem::path uniqueDestination(
    const std::filesystem::path& destinationFolder,
    const std::string& filename,
    std::set<std::string>& reservedPaths);
std::vector<PlannedMove> planOrganization(const std::filesystem::path& root);
std::vector<PlannedMove> planOldFiles(const std::filesystem::path& root);
PlannedMove planSingleFile(const std::filesystem::path& root,
                           const FileInfo& file);
void printMovePlan(const std::vector<PlannedMove>& plan);
void executeMoves(const std::vector<PlannedMove>& plan, History& history);
bool executeMove(const PlannedMove& move, History& history);

#endif