# Modernization Backlog

## Next

- [ ] Visually check the toolbar overflow menu and tooltip placement while
      dragging a window between monitors with different DPI settings.
- [ ] Verify cancellation on a slow or disconnected drive and check
      partially downloaded files with a live cloud provider.
- [ ] Verify the default browser opens both About links, and
      run the native application on ARM64 hardware.

## Proposed roadmap

These version numbers suggest an order of work. Release scope is still open.
The proposals draw on [JRpersonal's fork at 7b919dd](https://github.com/JRpersonal/spacemonger/tree/7b919dde593485cebe2e65509f80c99e76244673).
Invite focused PRs against our current `master`, starting with folder selection.
Keep our scan engine, cloud and quota accounting, deletion safeguards and
classic 3D interface. Use an isolated Windows profile when testing the fork.
Both applications write to the same settings key on startup.

### 1.4.8 — Scan a folder and act on results

- [ ] **Choose a folder or network share.** Add a Folder button to the drive
      dialog using `IFileOpenDialog` with `FOS_PICKFOLDERS`. Test local folders,
      mount points, UNC shares and long Unicode paths. For a subfolder, base
      percentages on scanned usage and omit drive free space from both live
      and final maps. Restore the previous map, zoom and visible selection
      if the new scan fails or the user cancels.
- [ ] **Accept drops from Explorer.** Scan a dropped drive or folder, or the
      parent of a dropped file. Ignore drops while a scan is active.
- [ ] **Accept a startup path.** Route `SpaceMonger.exe "D:\My Downloads"`,
      dropped paths and picker results through the same scan entry point.
      Test quoted paths, drive roots, missing folders and disconnected shares.
- [ ] **Show in Explorer.** Select the item in its containing folder from
      the context menu. Keep the existing double-click behavior.
- [ ] **Copy path and size.** Offer a plain path and a detailed copy with
      logical size and estimated disk usage. Exclude synthetic blocks.
- [ ] **Check version consistency locally.** Compare CMake, executable version
      resources, the About dialog and `README.TXT` against the intended tag.
      Test the check with a deliberate mismatch.

### 1.4.9 — Find files and navigate the map

- [ ] **Search by name.** Use Ctrl+F to highlight matches without moving
      blocks, F3 and Shift+F3 to navigate, and Esc to clear. Show the search
      scope and reach matches outside the current zoom or inside grouped
      blocks. Check responsiveness on a large tree and cancel obsolete work.
- [ ] **Make the folder path clickable.** Let users jump to any ancestor.
      Clear links when the tree changes. Test clicks during a rescan and
      keep the current folder visible in narrow windows at 200% scaling.
- [ ] **Offer file type colors.** Add a legend for video, images, audio,
      documents, archives, programs and other files. Keep mixed groups
      neutral and the classic palette as the default.
- [ ] **Add German.** Adapt the translation to our full settings, toolbar,
      scan notices and confirmation dialogs. Preserve saved language choices.
- [ ] **Preview settings immediately.** Cancel must restore all previous
      values, including colors, density, tooltip settings and language.

### 1.5.0 — Improve live scanning and reporting

- [ ] **Show scan progress in a status bar.** Keep the window responsive,
      support Esc to cancel and preserve access to skipped-folder details.
      Test closing the window during slow I/O and finalization.
- [ ] **Stabilize the live map.** On whole drives with reliable capacity
      data, keep the free-space block fixed and shrink a separate pending
      block as scanning progresses. Test geometry and hit targets, then
      compare throughput with the [live scan benchmark](docs/LIVE_SCAN_BENCHMARK.md).
- [ ] **Offer a dark palette.** Cover the treemap, borders and tooltips.
      Preserve classic controls and check contrast in Windows high contrast mode.
- [ ] **List the largest files and folders.** Rank the current scan by
      estimated disk usage with a bounded list. Let users locate each result
      on the map or in Explorer without starting another scan.
- [ ] **Export the list to CSV.** Use Save As with overwrite confirmation.
      Include the scan root, scan time, units and partial-result status.
      Test Unicode, regional separators, quoting, quotas and write failures.

### Ideas to evaluate later

- [ ] Assess headless CSV export after interactive export works. Distinguish
      partial scans from success and prevent output filename collisions.
- [ ] Evaluate self-contained HTML reports. Omit excluded paths from the
      exported data and avoid registering a custom URL protocol.
- [ ] Consider optional dimming of system folders while keeping totals visible.
- [ ] Measure the benefit of previewing a previous scan. Any disk cache
      should require opt-in, identify the volume, show the snapshot date,
      allow clearing stored paths and always run a fresh scan.
- [ ] Assess signing costs and WinGet distribution separately. Keep the
      standalone executable available directly.

### Features to leave out

Keep cleanup of temporary files, browser caches and the Recycle Bin outside
SpaceMonger. These actions can affect locations beyond the selected scan and
bypass the deletion lock. Leave out the administrator shortcut, donation
buttons, wholesale UI replacement and fork-specific release workflows.

## Version 1.4.7

- [x] Release each replaced info-tip icon and the last icon on view destruction
      ([#9](https://github.com/Daduck/spacemonger/pull/9)). Initialize the
      window class buffer before tooltip comparisons
      ([#8](https://github.com/Daduck/spacemonger/pull/8)). Both landed after
      [v1.4.6](https://github.com/Daduck/spacemonger/releases/tag/v1.4.6).
- [x] Run volume queries on the root worker. Distinguish cancellation from
      an unreadable root, report fatal failures ahead of partial results,
      and let `RequestStop()` drain pending work.
- [x] Restore zoom and visible selection after a failed or cancelled rescan.
      Run or open the file under the double-click.
- [x] Skip metadata opens for virtual files marked `RECALL_ON_OPEN`.
      Use reported allocation for other offline, unpinned and recall-on-data-access
      files. Count zero bytes when allocation metadata is unavailable.
- [x] Compare online-only and locally cached OneDrive files with Windows
      allocation metadata before and after scanning. Both passes matched
      without changing availability. The sample contained no partial files.
- [x] Retry cancellation if synchronous I/O starts during shutdown. Stop
      accessing the view and frame if the window closes during a scan.
- [x] Position tips on the monitor containing the anchor, use the owner's DPI
      and pass mouse clicks through to the underlying view.
- [x] Validate colors, retain valid settings when a combo box has no
      selection and offer all seven density levels. Check frame, view and
      palette creation before use.
- [x] Initialize tooltip timers, handle failed cursor lookups and preserve
      five-digit delays. Discard stale text and icons when tips are disabled.
- [x] Provide a toolbar overflow menu. Refresh the skipped-folder notice,
      system menu and unavailable-space label when changing languages.
- [x] Combine timestamp fields explicitly, check date conversions and
      format About link errors with the full Unicode URL.

The fixes for root cancellation, tooltip initialization, missing density
selection and safe `tolower` input overlap with
[PR #10](https://github.com/Daduck/spacemonger/pull/10).
They are integrated here independently. Monitor work-area handling and
the missing language selection guard were already present.

## Recently Completed

- [x] Show a fallback drive icon while shell lookups run. `App_drives`
      checks actual list rendering before and after the system drive
      lookup. The fallback can remain visible if the shell returns no icon.
- [x] Add MFC integration cases and allocation-failure coverage for scan startup,
      worker execution, finalization and engine reuse.
- [x] Confirm deletion, request a permanent-delete warning from Windows, preserve
      filename case and update ancestor sizes and counts after deletion.
- [x] Keep the previous result on cancellation and skip duplicate tree finalization.
- [x] Use quota-aware capacity numbers, 64-bit counters, TB/PB formatting and
      overflow-safe treemap splits. Show logical and estimated file sizes in tips.
- [x] Load drive labels and icons asynchronously, preserve settings edits across
      language changes, refresh French labels and synchronize selection commands.
- [x] Recheck x64 conversion warnings in DriveDialog.cpp and Freedoc.cpp.
      Neither warning reproduced in the local VS2022 Debug or Release builds.
- [x] Fix live snapshot ownership on allocation failure and exception paths; add allocation-failure regression coverage.
- [x] Make allocated-size API initialization safe for concurrent scan workers.
- [x] Report failed roots and partial scans, including access-denied directories and depth-limit truncation.
- [x] Reconcile current documentation and explicitly select C++17 in CMake.
- [x] Replace stale VS Code tasks with CMake configure/build/test tasks.
- [x] Remove local absolute compiler and SDK paths from VS Code C/C++ settings.
- [x] Document the VS Code workflow in BUILDING.md.
- [x] Fix GDI / HICON leak in CDriveDialog with automatic icon cleanup after lookup.

## Filesystem Scanning

- [x] Move scan traversal away from ANSI-only Win32 calls.
- [x] Add long-path-safe path construction before touching recursive scanning.
- [x] Add tests around path joining and file-size accounting before changing scan
      behavior.
- [x] Review reparse-point handling for modern Windows symlinks, mount points,
      and cloud placeholders.
- [x] **Multi-Threaded / Asynchronous Scanning**
      Implemented in AsyncScanEngine with background directory workers and a UI message loop. Throughput depends on the filesystem and live-layout work; measure before claiming a speedup.
- [x] **Live Progressive Treemap Rendering During Scan**
      Implemented with a 250 ms minimum interval and change detection. Snapshots own their copied names; layout work still holds the tree mutex.

## Code Health & Architecture

- [x] **Extract Treemap Layout Engine into a Pure Module**
      Implemented in TreemapLayout.cpp with headless layout and hit-testing regression coverage.
- [ ] Review remaining fixed-size buffers and format arguments outside the date and About paths.
- [ ] Decide whether remaining `CFolder` stubs (`RenameFile`, `FindFile`) should be implemented or removed.
- [x] **Unicode builds and filesystem paths (`_UNICODE` / `UNICODE`)**
      The app and test targets define both macros. File paths use wide strings
      from enumeration through display and shell operations. A scanner test
      checks CJK, Greek and Cyrillic names on disk. The two-letter language
      preference retains its ANSI registry format for compatibility.
- [x] Investigate C++ exceptions occasionally thrown in `FolderView` layout calculation for degenerate aspect ratios.

## Performance Optimizations

- [x] Allocate CFolder entry arrays lazily, starting at eight entries and doubling as needed.
- [x] Implement an Arena Allocator (Memory Pool) for filenames to prevent tiny heap fragmentation during large drive scans.
- [x] Use adaptive sorting in `CFolder::Finalize` (e.g., `std::sort` for small folders instead of an 8-pass Radix sort).
- [x] Store internal strings as `wchar_t*` instead of `char*` to eliminate `PathUtil::WideToAnsi` conversion overhead during scanning.
- [x] **Incremental Live-Scan Size Propagation (replace `ComputeLiveSizes` full-tree walk)**
      Workers propagate file-size deltas up the parent chain as batches arrive.
      This replaced the recursive `ComputeLiveSizes` pass on every render tick.
      The layout itself still holds the tree mutex.
      *Implemented (2026-12-06):* Combined with per-directory/256-file batched `m_treeMutex` commits, per-worker arenas for filename allocation, `FindFirstFileExW(..., FindExInfoBasic, ..., FIND_FIRST_EX_LARGE_FETCH)`, and ordinary file sizes read from enumeration data. On the 2,000,000-file benchmark fixture (`2000 × 1000`), scan-only wall time improved from `0.426 s` (`4,698,800` files/s) to `0.113 s` (`17,637,073` files/s), cutting worker mutation lock acquisitions from `2,002,000` to `8,001`.
- [ ] **Modernize `CFolder` Data Layout (Struct of Arrays -> Contiguous Structures)**
      `CFolder` manages five separately allocated arrays (`names`, `children`,
      `sizes`, `actualsizes`, `times`). Consider a single array of entries with
      automatic lifetime management. Measure layout and sorting performance
      before assuming a cache benefit.
- [x] Add a line-ending policy with `.gitattributes`.

## Platform & UI Modernization

- [x] **64-bit (x64) and ARM64 Build Support**
      Implemented Win32, x64, and ARM64 build presets and CI builds. CI runs tests on Win32 and x64. ARM64 has build and embedded manifest checks only.
- [x] **High-DPI Support (Per-Monitor V2) & Classic 3D Character Preservation**
      The application declares PerMonitorV2 and long-path awareness.
      The toolbar retains its beveled buttons and scales icons and text.
- [ ] **Filters and Exclusions (Low Priority)**: Add the ability to ignore certain paths (e.g., `.git`, `node_modules`) or filter by file extensions.

## Project Hygiene

- [x] Decide whether the original VC6 workspace files remain historical
      artifacts or should move under a legacy folder.
- [x] Add a CI workflow once the required Windows/MFC environment is confirmed.

## Architectural Decisions

These choices are deliberate. Preserve them when changing SpaceMonger.
The worker count and refresh interval below describe the current tuning.

### Modernize C++ and MFC incrementally (2026-07-03)

Keep the native Windows application and improve it in small, testable steps.
Static linking of MFC and the C++ runtime supports standalone distribution.

### Ship one small executable (2026-08-13)

Users should be able to download and run `SpaceMonger.exe` directly, without
an installer, a required ZIP archive or companion files. Publish documentation
and release notes on the [project website](https://andedammen.dk/spacemonger)
and GitHub Releases. Keep the executable compact as features are added.

### Preserve the classic 3D interface (2026-08-13)

The beveled buttons, solid colors and crisp Small Fonts lettering are part of
SpaceMonger's identity. Avoid applying ComCtl32 v6 themes that flatten the
button borders or introduce blue hover boxes.

### Keep scanning asynchronous and bounded

Run initial volume queries and directory enumeration on background workers so the UI
can process input and cancellation while the disk is busy. The default pool
uses 2 to 16 workers, with 4 when the hardware thread count is unknown.

### Show the treemap while scanning

Users should be able to spot large folders before the scan finishes. Render
snapshots when entries, scanned bytes or free space change. Limit updates to
once every 250 ms to leave time for scanning.

### Support Unicode and per-monitor DPI

Preserve exact filenames from enumeration through display and Windows shell
actions. Use a fallback font for characters missing from Small Fonts. Scale
the interface when the window moves between monitors so labels, buttons
and clickable regions stay aligned.

### Separate scanning from treemap layout

`AsyncScanEngine` owns traversal and scan progress. `TreemapEngine` computes
rectangles and hit targets from folder data. Keeping these responsibilities
separate lets the live and completed views share the same layout rules and
lets tests exercise geometry without touching the filesystem.

### Measure performance changes

Use the [live scan benchmark](docs/LIVE_SCAN_BENCHMARK.md) to compare scan
throughput and lock contention on the same workload. Verify file counts and
byte totals before interpreting timings. Record the workload and machine
alongside results so readers can judge where the measurements apply.

## Historical benchmark baseline

The following measurements predate the December 2026 batching and incremental
size propagation changes described under [Performance Optimizations](#performance-optimizations).
The current benchmark counts worker lock acquisitions directly.

- [x] Benchmark live-layout mutex hold time and scan throughput before implementing incremental size propagation.
      The opt-in benchmark and run instructions are in
      `docs/LIVE_SCAN_BENCHMARK.md`. On 2026-10-16, a Release x64 run on Windows
      10.0 build 26300 (AMD64 Family 26 Model 68 Stepping 0, AuthenticAMD;
      16 logical processors and 16 default scan workers) used 2,000 directories
      × 1,000 files and three alternating scan-only/live-layout pairs. All six
      samples matched the independent manifest: 2,000,000 files, 2,000 folders,
      and 4,098,266,080 selected logical bytes. Each live sample made two
      cadence-triggered layouts: an empty startup snapshot and one populated
      snapshot (1,339–1,776 treemap nodes), for six calls total and three
      populated calls. Median scan-only throughput was 4,698,800 files/s and
      9,628,466,081 bytes/s (0.426 s); live layout was 4,559,505 files/s and
      9,343,032,495 bytes/s (0.439 s), a −2.96% change and 13 ms longer median
      wall time. Layout held the tree mutex for 12.778 ms total over six calls
      (2.130 ms mean, 6.276 ms max; p95 bucket upper bound 4.194 ms) and waited
      0.019 ms total (0.016 ms max; p95 upper bound 0.004096 ms). Empty startup
      calls rounded to 0.000 ms hold; populated calls averaged about 4.26 ms.
      Worker mutation totals were derived from the verified file+folder count:
      6,006,000 acquisitions per mode across three runs. Instrumentation timed
      one deterministic mutation in 256 per worker. Scan-only sampled 23,489
      locks (71.703 ms wait, 3.053 µs mean, 0.500 ms max, p95 ≤16.384 µs; hold
      4.555 ms total, 0.194 µs mean, 0.078 ms max, p95 ≤0.512 µs). Live sampled
      23,488 locks (78.088 ms wait, 3.325 µs mean, 0.452 ms max, p95 ≤16.384 µs;
      hold 4.888 ms total, 0.208 µs mean, 0.085 ms max, p95 ≤0.512 µs).
      Fixture creation took 162.884 s, cleanup 67.131 s, and approximate
      temp-volume free-space change was 7.303 GB. We deferred incremental
      propagation because live layout added 13 ms per scan on this host and
      populated layout lock hold averaged 4.26 ms per call. This result
      is limited to this machine and deterministic fixture. Alternating order
      reduces but does not remove cache/order effects; larger-than-2M and
      real-drive workloads remain unverified.
