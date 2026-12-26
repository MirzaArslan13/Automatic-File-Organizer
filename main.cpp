#include "file_manager.h"
#include "history.h"
#include "monitor.h"
#include "organizer.h"
#include "report.h"
#include "scanner.h"

#include <algorithm>
#include <cctype>
#include <csignal>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>

namespace
{
    volatile std::sig_atomic_t monitorStopRequested = 0;

    void requestMonitorStop(int)
    {
        monitorStopRequested = 1;
    }

    int runMonitorMode(const std::filesystem::path& requestedRoot)
    {
        std::error_code error;
        const auto status = std::filesystem::symlink_status(requestedRoot, error);
        if (error || std::filesystem::is_symlink(status) ||
            !std::filesystem::is_directory(status))
        {
            std::cerr << "Monitor path must be an existing, non-symbolic-link directory: "
                      << requestedRoot.string();
            if (error)
            {
                std::cerr << " (" << error.message() << ')';
            }
            std::cerr << '\n';
            return 2;
        }

        const std::filesystem::path root =
            std::filesystem::absolute(requestedRoot, error).lexically_normal();
        if (error)
        {
            std::cerr << "Could not resolve monitor path: " << error.message() << '\n';
            return 2;
        }

        History history(root / "history.txt");
        std::mutex fileOperationMutex;
        std::mutex outputMutex;
        Monitor monitor(root, history, fileOperationMutex, outputMutex);

        monitorStopRequested = 0;
        std::signal(SIGINT, requestMonitorStop);
        std::signal(SIGTERM, requestMonitorStop);
        std::cout << "SMART FOLDER monitoring " << root.string()
                  << " (Ctrl+C to stop).\n";
        monitor.start();

        while (monitorStopRequested == 0)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }
        monitor.stop();
        return 0;
    }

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

            std::transform(answer.begin(), answer.end(), answer.begin(),
                           [](unsigned char character) {
                               return static_cast<char>(std::tolower(character));
                           });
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

    void printFiles(const std::vector<FileInfo>& files)
    {
        if (files.empty())
        {
            std::cout << "No files found.\n";
            return;
        }

        for (const FileInfo& file : files)
        {
            std::cout << file.name << " | " << file.extension << " | "
                      << formatBytes(file.size) << " | "
                      << formatFileTime(file.modified) << " | "
                      << file.path.string() << '\n';
        }
        std::cout << "Total: " << files.size() << " file(s).\n";
    }

    int readMenuChoice()
    {
        std::string input;
        std::cout << "Enter your choice: ";
        if (!std::getline(std::cin, input))
        {
            return 0;
        }

        try
        {
            std::size_t parsed = 0;
            const int choice = std::stoi(input, &parsed);
            if (parsed == input.size())
            {
                return choice;
            }
        }
        catch (const std::exception&)
        {
        }

        return -1;
    }

    void printMenu(const std::filesystem::path& root, bool monitoring)
    {
        std::cout << "\n========== SMART FOLDER ==========\n"
                  << "Current folder: " << root.string() << '\n'
                  << "Monitoring: " << (monitoring ? "running" : "stopped") << '\n'
                  << "1. Scan Folder\n"
                  << "2. Organize Files\n"
                  << "3. Manage Old Files\n"
                  << "4. Clean Temporary Files\n"
                  << "5. Find Duplicates\n"
                  << "6. Storage Report\n"
                  << "7. Activity History\n"
                  << "8. Start Background Monitoring\n"
                  << "9. Stop Background Monitoring\n"
                  << "10. Select Folder\n"
                  << "0. Exit\n"
                  << "==================================\n";
    }
}

int main(int argc, char* argv[])
{
    if (argc == 3 && std::string(argv[1]) == "--monitor")
    {
        return runMonitorMode(argv[2]);
    }
    if (argc != 1)
    {
        std::cerr << "Usage: smart_folder [--monitor <existing-folder>]\n";
        return 2;
    }

    std::error_code error;
    std::filesystem::path executable = std::filesystem::absolute(argv[0], error);
    if (error)
    {
        executable = std::filesystem::current_path();
    }
    const std::filesystem::path sampleFolder =
        executable.parent_path() / "sample_downloads";

    std::filesystem::create_directories(sampleFolder, error);
    if (error)
    {
        std::cerr << "Could not create the sample folder: " << error.message() << '\n';
        return 1;
    }

    std::filesystem::path root = std::filesystem::absolute(sampleFolder, error);
    if (error)
    {
        root = sampleFolder;
    }

    History history(root / "history.txt");
    std::mutex fileOperationMutex;
    std::mutex outputMutex;
    Monitor monitor(root, history, fileOperationMutex, outputMutex);
    bool selectedFolderNeedsApproval = false;

    while (true)
    {
        printMenu(root, monitor.isRunning());
        const int choice = readMenuChoice();

        if (choice == 0)
        {
            monitor.stop();
            std::cout << "Goodbye!\n";
            return 0;
        }

        switch (choice)
        {
            case 1:
            {
                std::lock_guard<std::mutex> lock(fileOperationMutex);
                printFiles(scanFiles(root));
                break;
            }
            case 2:
            {
                std::lock_guard<std::mutex> lock(fileOperationMutex);
                const std::vector<PlannedMove> plan = planOrganization(root);
                if (plan.empty())
                {
                    std::cout << "No files need to be moved.\n";
                    break;
                }

                printMovePlan(plan);
                if (askYesNo("Apply these moves?"))
                {
                    executeMoves(plan, history);
                }
                else
                {
                    std::cout << "No files were moved.\n";
                }
                break;
            }
            case 3:
            {
                std::lock_guard<std::mutex> lock(fileOperationMutex);
                manageOldFiles(root, history);
                break;
            }
            case 4:
            {
                std::lock_guard<std::mutex> lock(fileOperationMutex);
                cleanTemporaryFiles(root, history);
                break;
            }
            case 5:
            {
                std::lock_guard<std::mutex> lock(fileOperationMutex);
                showDuplicates(root);
                break;
            }
            case 6:
            {
                std::lock_guard<std::mutex> lock(fileOperationMutex);
                showStorageReport(root);
                break;
            }
            case 7:
            {
                history.show(std::cout);
                break;
            }
            case 8:
            {
                if (selectedFolderNeedsApproval)
                {
                    std::lock_guard<std::mutex> lock(fileOperationMutex);
                    const std::vector<PlannedMove> plan = planOrganization(root);
                    std::cout << "Current files that match the organizer rules:\n";
                    printMovePlan(plan);
                    if (!askYesNo("Allow background monitoring to organize new completed downloads in this folder?"))
                    {
                        std::cout << "Monitoring was not started.\n";
                        break;
                    }
                    selectedFolderNeedsApproval = false;
                }
                monitor.start();
                break;
            }
            case 9:
                monitor.stop();
                break;
            case 10:
            {
                monitor.stop();
                std::cout << "Enter an existing folder path: ";
                std::string selected;
                if (!std::getline(std::cin, selected) || selected.empty())
                {
                    std::cout << "Folder selection cancelled.\n";
                    break;
                }

                const std::filesystem::path candidate(selected);
                const auto status = std::filesystem::symlink_status(candidate, error);
                if (error || !std::filesystem::is_directory(status) ||
                    std::filesystem::is_symlink(status))
                {
                    std::cerr << "Invalid folder (it must exist and must not be a symbolic link).";
                    if (error)
                    {
                        std::cerr << " " << error.message();
                    }
                    std::cerr << '\n';
                    error.clear();
                    break;
                }

                root = std::filesystem::absolute(candidate, error).lexically_normal();
                if (error)
                {
                    std::cerr << "Could not resolve the selected path: "
                              << error.message() << '\n';
                    error.clear();
                    break;
                }
                history.setPath(root / "history.txt");
                monitor.setRoot(root);
                selectedFolderNeedsApproval = true;
                std::cout << "Selected folder: " << root.string() << '\n';
                break;
            }
            default:
                std::cout << "Invalid choice. Enter a number from 0 to 10.\n";
                break;
        }
    }
}
