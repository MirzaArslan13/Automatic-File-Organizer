# SMART FOLDER
## An Automatic File Organizer and Storage Management System

SMART FOLDER is a C++17 file organizer for Windows and Ubuntu. It can scan and organize a folder on demand, or monitor new downloads in the background. It starts in the local `sample_downloads` folder and never selects a real Downloads folder automatically.

### Safety at a glance

- Manual organization previews planned moves and asks for confirmation.
- Background monitoring only processes new files after their size and modification time remain stable across scans.
- Temporary-file deletion is interactive; duplicate detection never deletes anything.
- Existing destination files are preserved. Symbolic links and incomplete `.crdownload`/`.part` downloads are skipped.
- The Ubuntu systemd setup explicitly targets `$HOME/Downloads`; disable it with the command below whenever you want.

## Project files

| File | Responsibility |
| --- | --- |
| `main.cpp` | Menu, folder selection, confirmations, and program lifecycle |
| `scanner.h/.cpp` | Reads file names, extensions, sizes, and modification times; skips symbolic links |
| `organizer.h/.cpp` | Plans category and age-based moves, resolves name collisions, and moves files |
| `file_manager.h/.cpp` | Old-file actions, interactive temporary cleanup, and duplicate detection |
| `report.h/.cpp` | Counts files and storage by category, including Archive and Backup |
| `history.h/.cpp` | Thread-safe activity log in `history.txt` |
| `monitor.h/.cpp` | Five-second background scan and completed-download stability checks |
| `tests.cpp` | Focused tests for age limits, duplicates, and filename collisions |
| `.vscode/tasks.json` | VS Code build and test tasks |
| `Guide of VS code` | Windows and VS Code quick-start guide |
| `sample_downloads/` | Safe, local default folder |

## Install on Windows 10/11

1. Install [Visual Studio Code](https://code.visualstudio.com/).
2. In VS Code, open **Extensions** (`Ctrl+Shift+X`), search for **C/C++** by Microsoft, and install it.
3. Install MSYS2 from [msys2.org](https://www.msys2.org/).
4. Open **MSYS2 UCRT64** from the Start menu and install GCC:

   ```bash
   pacman -Syu
   pacman -S --needed mingw-w64-ucrt-x86_64-gcc
   ```

   If the first command asks to close the terminal, close it, reopen **MSYS2 UCRT64**, and run `pacman -Syu` again before installing GCC.
5. Add `C:\msys64\ucrt64\bin` to the Windows `PATH`, then open a new PowerShell terminal and verify:

   ```powershell
   g++ --version
   ```

6. In VS Code, use **File > Open Folder** to open the folder containing `main.cpp`.

## Build and run in PowerShell

Open a PowerShell terminal in the project directory:

```powershell
g++ -std=c++17 -Wall -Wextra -Wpedantic -pthread main.cpp scanner.cpp organizer.cpp file_manager.cpp report.cpp history.cpp monitor.cpp -o smart_folder.exe
.\smart_folder.exe
```

The default target is `<project directory>\sample_downloads`. Select another existing folder with menu option **10**. A selected folder is not organized silently: the application previews and requests confirmation before moves. Organizing always presents the planned moves and asks before applying them.

## Ubuntu deployment without VS Code

VS Code is optional on Ubuntu. Install the compiler and Git, clone the repository, and build from a terminal:

```bash
sudo apt update
sudo apt install build-essential git
git clone https://github.com/MirzaArslan13/Automatic-File-Organizer.git
cd Automatic-File-Organizer
g++ -std=c++17 -Wall -Wextra -Wpedantic -pthread main.cpp scanner.cpp organizer.cpp file_manager.cpp report.cpp history.cpp monitor.cpp -o smart_folder
```

To test the monitor manually against your Downloads folder:

```bash
./smart_folder --monitor "$HOME/Downloads"
```

This mode watches for new completed files and organizes them after multiple stable scans. It does not automatically process files that were already present when it started, and it never deletes files. Stop it with `Ctrl+C`.

### Start monitoring at login

Create a user-level systemd service. The paths below match the default clone location `~/Automatic-File-Organizer`:

```bash
mkdir -p "$HOME/.config/systemd/user"
cat > "$HOME/.config/systemd/user/smart-folder.service" <<'EOF'
[Unit]
Description=SMART FOLDER Downloads monitor
After=default.target

[Service]
Type=simple
WorkingDirectory=%h/Automatic-File-Organizer
ExecStart=%h/Automatic-File-Organizer/smart_folder --monitor %h/Downloads
Restart=on-failure
RestartSec=5

[Install]
WantedBy=default.target
EOF

systemctl --user daemon-reload
systemctl --user enable --now smart-folder.service
systemctl --user status smart-folder.service
```

Confirm the output includes `Loaded: ... enabled` and `Active: active (running)`. To view service logs:

```bash
journalctl --user -u smart-folder.service -f
```

The repository folder name must match the service's `WorkingDirectory` and `ExecStart` paths; edit both if you cloned it under a different name. Stop or disable automatic monitoring with:

```bash
systemctl --user disable --now smart-folder.service
```

The service handles new completed downloads after it starts; it does not reorganize files that were already in Downloads when monitoring began. It never automatically deletes files.

## Build with VS Code

The checked-in `.vscode/tasks.json` provides:

- **Terminal > Run Build Task** (`Ctrl+Shift+B`): build the application.
- **Terminal > Run Task > Build Smart Folder tests**: build the test executable.

Run the test executable from the project directory:

```powershell
.\smart_folder_tests.exe
```

## Create disposable test files

The following commands create test data in the safe sample folder. They create folders as needed and set modification times for the age-rule tests. Run them from the project directory:

```powershell
$root = Join-Path (Get-Location) 'sample_downloads'
New-Item -ItemType Directory -Force -Path $root, (Join-Path $root 'Images') | Out-Null

Set-Content (Join-Path $root 'holiday.JPG') 'photo'
Set-Content (Join-Path $root 'report.pdf') 'pdf'
Set-Content (Join-Path $root 'unfinished.crdownload') 'partial download'
Set-Content (Join-Path $root 'unfinished.part') 'partial download'
Set-Content (Join-Path $root 'temporary.tmp') 'old temporary data'
Set-Content (Join-Path $root 'old_temporary.temp') 'old temporary data'
Set-Content (Join-Path (Join-Path $root 'Images') 'holiday.jpg') 'photo'

(Get-Item (Join-Path $root 'temporary.tmp')).LastWriteTime = (Get-Date).AddDays(-31)
(Get-Item (Join-Path $root 'old_temporary.temp')).LastWriteTime = (Get-Date).AddDays(-31)
(Get-Item (Join-Path $root 'unfinished.crdownload')).LastWriteTime = (Get-Date).AddDays(-60)
(Get-Item (Join-Path $root 'unfinished.part')).LastWriteTime = (Get-Date).AddDays(-60)

Set-Content (Join-Path $root 'age_90.pdf') '90 day boundary test'
Set-Content (Join-Path $root 'age_365.pdf') '365 day boundary test'
Set-Content (Join-Path $root 'age_366.pdf') 'backup boundary test'
(Get-Item (Join-Path $root 'age_90.pdf')).LastWriteTime = (Get-Date).AddDays(-91)
(Get-Item (Join-Path $root 'age_365.pdf')).LastWriteTime = (Get-Date).AddDays(-365).AddHours(1)
(Get-Item (Join-Path $root 'age_366.pdf')).LastWriteTime = (Get-Date).AddDays(-366)
```

Menu **5** should list `holiday.JPG` and `Images\holiday.jpg` as possible duplicates because their names match without regard to case and their sizes match. Menu **2** should show `holiday.JPG` targeting `Images\holiday (1).JPG` rather than overwriting the existing file. Age handling is based on the actual last-write timestamp; `age_90.pdf`, `age_365.pdf`, and `age_366.pdf` demonstrate the greater-than-90 and greater-than-365 rules while avoiding a timing race at the exact second boundary. Menu **4** asks before deleting each old `.tmp`/`.temp` file and does not offer the incomplete downloads.

## Feature examples

- **Scan:** prints each regular file's name, normalized extension, size, last-write time, and path.
- **Organize:** prints source-to-destination paths, asks `Apply these moves?`, then reports each successful move. Unknown extensions are left alone.
- **Old files:** files over 365 days go to `Backup`; files over 90 and up to 365 days go to `Archive`. The 365-day condition is checked first.
- **Temporary cleanup:** displays each eligible old `.tmp` or `.temp` file and requests an individual `y/n` response. Nothing is deleted without that response.
- **Duplicates:** reports candidate groups by case-insensitive file name and exact size. It never removes duplicates.
- **Storage report:** prints a total file count and size, followed by per-category counts and sizes, including `Archive` and `Backup`.
- **History:** successful moves and confirmed deletions are appended to `history.txt` with a local timestamp, action, source, and (for moves) destination.
- **Monitoring:** watches direct files in the selected folder every five seconds. It ignores files that existed when monitoring started and incomplete `.crdownload`/`.part` files. A newly discovered file must have unchanged size and modification time across consecutive scans before it is considered. Background monitoring never asks for deletion confirmation and never deletes files.

Representative console messages:

```text
2 planned move(s).
Apply these moves? (y/n):
Moved: ...\holiday.JPG -> ...\Images\holiday (1).JPG
```

```text
Possible duplicates (same name and size; files were not changed):
Group (0.00 KB):
  ...\holiday.JPG
  ...\Images\holiday.jpg
```

```text
Temporary file: ...\temporary.tmp (...)
Delete this file? (y/n):
```

Exact counts and sizes depend on the files in the selected folder.

Example scan line:

```text
holiday.JPG | .jpg | 0.01 KB | 2026-12-26 12:00:00 | C:\...\sample_downloads\holiday.JPG
```

Example age plan and history entry:

```text
C:\...\age_100.pdf -> C:\...\Archive\age_100.pdf
C:\...\age_366.pdf -> C:\...\Backup\age_366.pdf
2026-12-26 12:00:00 | Age-based move | C:\...\age_366.pdf -> C:\...\Backup\age_366.pdf
```

Example report and monitoring messages:

```text
Storage report for C:\...\sample_downloads
Total files: 8
Total storage: 24.00 KB
By category:
  Archive: 1 file(s), 2.00 KB
  Backup: 1 file(s), 3.00 KB
```

```text
Background monitoring started (checks every 5 seconds).
Background organizer processed a completed download.
Background monitoring stopped.
```

The values above are illustrative; actual paths, timestamps, counts, and sizes depend on the test files.

## Simple module overview

- **Scanner:** lists direct files and files one level down in the known category, Archive, and Backup folders. It reads metadata with `std::filesystem` and reports filesystem errors.
- **Organizer:** builds a move plan. It applies age rules before extension sorting, recognizes uppercase extensions, skips unknown extensions and already-organized files, and picks a new filename when a destination exists.
- **File manager:** handles age-based maintenance, confirms every temporary-file deletion interactively, and finds duplicate candidates without deleting them.
- **Monitor:** owns a `std::thread` controlled by `std::atomic` flags. It compares snapshots and shares a mutex with menu operations.
- **History and report:** persist successful actions and summarize files and bytes without including the history log itself.
- **Main menu:** keeps the app on a sample folder by default, validates manual folder selections, confirms potentially destructive or moving actions, and joins the monitor before exit.

## Operating Systems concepts

- **Threads and synchronization:** a background worker uses `std::thread`; `std::atomic<bool>` controls its state, while a shared `std::mutex` prevents the monitor and menu from moving/deleting the same files concurrently.
- **File-system abstraction:** `std::filesystem` provides paths, directory iteration, timestamps, metadata, directory creation, moves, and removal.
- **Critical sections:** file operations are serialized while the shared mutex is held.
- **Safe resource cleanup:** the monitor is stopped and joined before program exit; the class destructor also stops it.
- **Race avoidance for downloads:** a candidate must have the same size and modification timestamp over more than one scan before it can be moved.
- **Error handling and permissions:** filesystem APIs use `std::error_code` where practical; failures are reported rather than terminating the menu.

## Short project report

### Introduction

SMART FOLDER is a C++17 console system that organizes files from a user-selected folder and reports storage use. It demonstrates operating-system ideas through filesystem access, concurrency, synchronization, and safe resource management.

### Problem statement

Downloads folders accumulate mixed file types, old files, temporary files, and possible duplicates. Manually arranging this data is time-consuming, while unattended file changes can be unsafe.

### Objectives

Scan file metadata; classify known extensions; move older files according to last-write age; request permission before deleting temporary files; find duplicate candidates; record successful actions; report storage; and monitor completed downloads safely.

### System architecture

`main.cpp` coordinates the console menu and shared objects. `scanner` supplies file metadata to `organizer`, `file_manager`, and `report`. `organizer` produces and executes collision-safe move plans. `monitor` uses the same organizer and shares the operation mutex with menu actions. `history` records successful changes.

### Modules

The system contains a scanner, extension organizer, old-file manager, temporary-file cleaner, duplicate finder, storage report, activity history, background monitor, and menu/controller.

### Algorithms

1. Iterate the root and recognized one-level subfolders; ignore symlinks and non-regular files.
2. For a move plan, skip files already in Archive/Backup, compare last-write age to 365 days first and 90 days second, then classify remaining known extensions.
3. Reserve planned destination names and append numbered suffixes to prevent collisions.
4. For temporary files, require `.tmp`/`.temp` and age greater than 30 days, then ask before each removal.
5. Group duplicate candidates by lower-cased name and exact byte size.
6. During monitoring, compare file size and modification time on consecutive five-second scans; organize only stable files not present at monitor startup.

### Testing

`tests.cpp` checks the 30-, 90-, and 365-day boundaries, age routing, case-insensitive duplicate grouping, and collision naming. The PowerShell fixture commands additionally provide interactive examples for scanning, organizing, incomplete-download skipping, reporting, and history.

### Conclusion

SMART FOLDER automates routine classification while keeping moves reviewable, deletions interactive, and duplicates untouched. Its background worker demonstrates synchronization without taking interactive input.

### Future improvements

Possible extensions include recursive scanning with explicit depth limits, content-hash duplicate verification, configurable categories, a graphical interface, and persistent monitor state.

## 20 likely viva questions and answers

1. **What is SMART FOLDER?** A C++17 console application that organizes and reports files in a selected folder.
2. **Why use `std::filesystem`?** It provides portable path, directory, metadata, and file-operation APIs.
3. **Why is the sample folder the default?** It prevents accidental operations on a user's real Downloads folder.
4. **How are extensions handled?** Extensions are converted to lowercase before category matching.
5. **What happens to unknown extensions?** They remain where they are.
6. **How are collisions handled?** A numbered suffix is chosen instead of overwriting the destination.
7. **Which timestamp determines file age?** The file's last modification time.
8. **Why check 365 days before 90 days?** The older group must go to Backup rather than being caught by the broader Archive range.
9. **What happens at exactly 365 days?** The file belongs in Archive; Backup requires an age greater than 365 days.
10. **What happens at exactly 90 days?** It stays in its extension category; Archive requires an age greater than 90 days.
11. **How does temporary cleanup work?** It finds old `.tmp`/`.temp` files and asks before each deletion.
12. **Why skip `.crdownload` and `.part`?** They commonly represent downloads that have not completed.
13. **Does duplicate detection delete files?** No; it only reports candidates with matching names and sizes.
14. **Why is matching name and size only a candidate?** Different files can have the same name and size; content hashing would be stronger.
15. **What is a race condition?** An outcome that depends on the timing of concurrent operations on shared data or files.
16. **How are concurrent file operations protected?** A mutex serializes the background worker and menu file operations.
17. **Why use an atomic flag?** It lets the monitor thread safely observe start/stop state without a data race.
18. **How does monitoring decide a download is complete?** It requires unchanged size and last-write time over multiple scans.
19. **Why join the worker thread?** Joining ensures the background operation finishes before its owner and shared objects are destroyed.
20. **How are successful operations audited?** The program appends a timestamp, action, source, and optional destination to `history.txt`.
