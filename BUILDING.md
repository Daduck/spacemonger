# Building SpaceMonger

SpaceMonger is built using CMake and the Visual Studio 2022 MSVC toolchain, supporting native 32-bit (x86), 64-bit (x64), and ARM64 Windows targets.

## Prerequisites

- Visual Studio 2022 with Desktop development with C++, MSVC v143 and a Windows SDK
- `C++ MFC for latest v143 build tools (x86 & x64)` for Win32 and x64
- ARM64 build tools and the ARM64/ARM64EC MFC component for ARM64
- CMake 3.25 or newer

If configure fails with `MFC headers were not found` or the compiler cannot find `afxwin.h`, install the MFC component from Visual Studio Installer and rerun the configure command.

## Command Line

Run these commands from the repository root in PowerShell. Use
`cmake --list-presets=all` to see the configure, build and test presets.

### 64-bit (x64) — Recommended

```powershell
cmake --preset vs2022-x64
cmake --build --preset vs2022-x64-debug
ctest --preset vs2022-x64-debug

# Optimized Release build:
cmake --build --preset vs2022-x64-release
ctest --preset vs2022-x64-release
```

The Release executable is written to `build/vs2022-x64/Release/SpaceMonger.exe`.

### 32-bit (Win32 / x86)

```powershell
cmake --preset vs2022-win32
cmake --build --preset vs2022-win32-debug
ctest --preset vs2022-win32-debug
cmake --build --preset vs2022-win32-release
ctest --preset vs2022-win32-release
```

The Release executable is written to `build/vs2022-win32/Release/SpaceMonger.exe`.

### ARM64 (Windows on ARM)

```powershell
cmake --preset vs2022-arm64
cmake --build --preset vs2022-arm64-debug
cmake --build --preset vs2022-arm64-release
.\tools\smoke-test.ps1 -Path build/vs2022-arm64/Release/SpaceMonger.exe -ManifestOnly
```

The Release executable is written to `build/vs2022-arm64/Release/SpaceMonger.exe`.

## Visual Studio

Open the generated solution `build/vs2022-x64/SpaceMonger.sln` or `build/vs2022-win32/SpaceMonger.sln` after configuring with CMake.

Do not open `legacy/SpaceMonger.dsw` in modern Visual Studio as the primary workflow; it is the historical Visual C++ 6 workspace.

## VS Code

Open the folder and select your desired CMake configure preset (`vs2022-x64`, `vs2022-win32`, or `vs2022-arm64`) using the CMake Tools extension, or run the command-line presets from the integrated terminal.
The checked-in VS Code tasks configure and build Win32. The default test task
builds and runs Win32 Debug, regardless of the CMake Tools preset.

## Validation coverage

CMake explicitly requires C++17 and builds the MFC application as Unicode
(`UNICODE` and `_UNICODE`) with static MFC and the static runtime. CI builds
Debug and Release for Win32, x64, and ARM64. Each Win32 and x64 configuration
runs 26 CTest cases. ARM64 has build and manifest coverage only.

The [App_test](tests/App_test.cpp) console executable includes the application
sources, dialogs and resources. It runs nine integration cases.
Dialogs may appear briefly. CTest runs each case serially with a 20-second
timeout.

| Case | What it checks |
| --- | --- |
| `App_deletion` | Nested file and folder removal and ancestor totals in memory |
| `App_resize` | Selection, title and menu updates, confirmation and simulated shell results |
| `App_settings` | Color bounds, density choices, missing selections, language changes and Cancel |
| `App_navigation` | Monitor placement and UI scale, tooltip hit testing, delays and icons, translated labels, double-click targeting, cancellation and closing the frame mid-scan |
| `App_about` | Localized button labels, clicks and failure messages in the About dialog for all three language choices, with a simulated browser failure |
| `App_counters` | File and folder counts above 32 bits |
| `App_cancel` | Retention of the previous tree and path when a scan is cancelled |
| `App_commit` | Scanning a temporary file, removing it and rescanning the empty directory |
| `App_drives` | Drive letters, visible icons before and after the system drive lookup, and selection |

The navigation and About cases intercept file and browser launches.
The CTest scenarios never submit a real shell delete. `App_commit` creates
and removes its own temporary file and directory.
Run just the integration cases with `ctest --preset vs2022-x64-debug -L integration`.

Scanner regression tests create temporary directories, including a Unicode-named
folder and files checked for exact names, and an access-denied fixture whose
permissions are restored before cleanup. They cover missing and empty roots,
partial scans, cancellation, stopping with work pending, timestamp handling
and snapshot lifetime. An anonymous Windows pipe exercises synchronous I/O
interruption during a read and cancellation just before it starts. Disk usage
tests combine simulated cloud attributes with sparse and compressed files
where supported by the temporary volume. Separate fault-injection
cases exercise startup allocations, worker failure and final sorting. Each
checks that the same engine can start another scan after failure.
Run with a bounded timeout when investigating hangs:

```powershell
ctest --preset vs2022-x64-debug --timeout 60
```

CI inspects the embedded manifest in `SpaceMonger.exe` for each build
configuration. It checks for duplicate DPI, long-path and execution-level
settings. On Win32 and x64 the smoke
test also launches the application, checks that it is still running after
five seconds and stops that process. Startup loads and saves the current
user's SpaceMonger registry settings. Use `-ManifestOnly` to skip startup.

```powershell
.\tools\smoke-test.ps1 -Path build/vs2022-x64/Release/SpaceMonger.exe
```

## Interactive checks

- To exercise the Windows Recycle Bin, run
  `.\build\vs2022-x64\Release\App_test.exe recycle` on a local fixed drive
  with recycling enabled. This opt-in case creates its own temporary file,
  checks USER object counts over 256 shell icon lookups and confirms only
  the application's prompt for that file. It checks deletion, the updated
  map and the rescan. Check the Recycle Bin for `SpaceMonger-QA.txt` from
  the printed fixture directory. Windows may show additional prompts.
- Scan a drive, zoom in, select a file and cancel a reload. Check the
  previous zoom and selection. Repeat with a slow drive and compare a
  failed root with a partial scan.
- Compare cached and online-only cloud files against provider metadata.
  Check whether scanning changes their local availability.
- Move the window between monitors at different scales. Check toolbar
  overflow, the skipped-folder notice and tooltip placement in a narrow window.
- With info-tip icons enabled, hover over many different items and watch
  the process's USER object count for sustained growth. Then disable icons
  and check that the old icon disappears.
- Check the About links and their failure messages for all three language options.
  Verify shell operations on disposable data only.

See the [backlog](BACKLOG.md#next) for known issues and the
[live scan benchmark](docs/LIVE_SCAN_BENCHMARK.md) for optional performance
measurements. The benchmark is excluded from normal builds and CTest.
