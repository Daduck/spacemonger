# SpaceMonger

SpaceMonger is a native Windows disk-space visualizer with a classic MFC
interface, background scanning, and a live treemap.

Download the standalone executable from
[the release website](https://andedammen.dk/spacemonger).
Choose the x86, x64 or ARM64 executable for your system. No installer or
companion files are required.

[SpaceMonger 1.4.7](https://github.com/Daduck/spacemonger/releases/tag/v1.4.7)
restores your zoom and visible selection after a cancelled rescan and improves
cloud file accounting. See [changes in 1.4.7](BACKLOG.md#version-147) for details.

- [Build and test instructions](BUILDING.md): Visual Studio 2022, CMake, and Win32/x64/ARM64 presets.
- [User guide and change history](README.TXT): usage, disk accounting, and partial scan results.
- [Architectural decisions](BACKLOG.md#architectural-decisions) explain which design choices to preserve and why.
- [Backlog](BACKLOG.md) tracks priorities and completed work.
- [License](LICENSE.txt).

## Reading the map

Choose **Open** to scan a drive. The treemap refreshes at most once every
250 ms when the entry count, scanned bytes or free space changes. Double-click a
folder header to zoom in. Right-click an item for **Properties** or use
**Setup** on the toolbar to change display settings. In narrow windows,
use the **»** menu to reach hidden toolbar commands.

- Rectangle area represents estimated disk usage. File tips can show both
  logical size and estimated usage. Hard links count once per directory
  entry. The scanner skips symbolic links, junctions and other name-surrogate
  reparse points. Files marked for recall on open count as zero bytes
  without being opened by the scanner. For other offline, unpinned or
  recall-on-data-access files, it queries allocation metadata without
  reading contents. A failed lookup counts as zero bytes and may understate
  local usage.
- If the root cannot be read, the scan fails. If a subtree is inaccessible or
  exceeds the depth limit, the result is partial. Click the skipped-folder
  notice to inspect up to 4,096 recorded paths. On a partial whole-drive
  scan, “Unavailable (estimate)” represents the positive difference between
  used space and scanned usage when caller and volume free space agree.
- A cancelled or failed rescan restores the previous tree, zoom and any
  selection still visible. Volume queries run on a worker thread. Pending
  filesystem calls can delay shutdown after you click **Cancel**.
- Deletion requires confirmation. After Windows reports success, SpaceMonger
  updates the tree and counts even with automatic rescanning off. Reload the
  drive to measure free space again.

## Implementation history

- [Treemap design](docs/superpowers/specs/2026-08-15-treemap-layout-engine-design.md)
- [Treemap plan](docs/superpowers/plans/2026-08-15-treemap-layout-engine.md)
- [Live-scan design](docs/superpowers/specs/2026-08-15-live-progressive-treemap-scan-design.md)
- [Live-scan plan](docs/superpowers/plans/2026-08-15-live-progressive-treemap-scan.md)
- [About dialog design and verification](docs/superpowers/specs/2026-09-15-about-dialog-design.md)

These records preserve the original plans. Their status notes describe later changes.
