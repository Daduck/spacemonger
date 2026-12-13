# SpaceMonger

SpaceMonger is a native Windows disk-space visualizer with a classic MFC
interface, background scanning, and a live treemap.

Download the standalone executable from
[the release website](https://andedammen.dk/spacemonger).
No installer or companion files are required.

- [Build and test instructions](BUILDING.md): Visual Studio 2022, CMake, and Win32/x64/ARM64 presets.
- [User guide and limitations](README.TXT): usage, disk accounting, and partial scan results.
- [Architectural decisions](BACKLOG.md#architectural-decisions) explain which design choices to preserve and why.
- [Backlog](BACKLOG.md) tracks priorities and completed work.
- [License](LICENSE.txt).

The build explicitly selects C++17 and Unicode. Filesystem paths and names
remain wide strings through the MFC UI and Windows shell actions. Treemap names
keep the classic Small Fonts face where it supports their characters and use
an installed Unicode font for unsupported scripts. Live updates run at most
every 250 ms and skip unchanged scans. Failed roots are reported as errors;
unreadable or depth-limited subtrees produce a non-modal partial-result notice.
Partial whole-drive scans also show an “Unavailable (estimate)” treemap block
for unaccounted volume usage when the caller and volume free-space totals
agree. Canceling a rescan keeps the last successful result. Deletion requires
confirmation and updates folder totals and counts even with auto-rescan off.

Historical implementation records:

- [Treemap design](docs/superpowers/specs/2026-08-15-treemap-layout-engine-design.md)
- [Treemap plan](docs/superpowers/plans/2026-08-15-treemap-layout-engine.md)
- [Live-scan design](docs/superpowers/specs/2026-08-15-live-progressive-treemap-scan-design.md)
- [Live-scan plan](docs/superpowers/plans/2026-08-15-live-progressive-treemap-scan.md)
- [About dialog design and verification](docs/superpowers/specs/2026-09-15-about-dialog-design.md)

These records preserve the original plans. Their status notes describe later changes.
