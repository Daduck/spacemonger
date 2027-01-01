SpaceMonger user guide
----------------------

The latest published release is 1.4.6. This guide describes the current
source, including the unreleased changes listed under WHAT'S NEW.


INTRODUCTION
------------

SpaceMonger shows how files and folders use disk space. Larger rectangles
represent more space. A folder contains the rectangles for its contents.


SYSTEM REQUIREMENTS AND INSTALLATION
------------------------------------

Choose the standalone SpaceMonger.exe for your Windows architecture
(x86, x64 or ARM64). Save it in a folder of your choice and double-click
it to run. No installer or companion files are required.

Downloads and release notes are available at

    https://andedammen.dk/spacemonger


FIRST-TIME INSTRUCTIONS
-----------------------

Click "Open", choose a drive and click "OK". The map fills in as the
scan progresses. Use "Free Space" to show or hide unused space.

Double-click a folder heading to zoom in, or select it and click
"Zoom In". "Zoom Out" goes up one level. "Zoom Full" shows the whole
drive. Double-clicking a file asks Windows to open or run it. Only
open files you trust.

Right-click an item for actions such as Properties. Use "Setup" on the
toolbar to change colors, density, language and tooltip delays. When
the window is narrow, the double-chevron button opens a menu with the
remaining toolbar commands, including Setup and About when hidden.

Use "Reload" to scan again. If you cancel or the scan fails, the previous
map and zoom level return. The selection returns if the item is still
visible. Windows may take time to finish a pending drive or network
request even after you click Cancel.

To delete an item, select it and click "Delete". Check the full path and
estimated disk usage before confirming. SpaceMonger asks Windows to use
the Recycle Bin and to warn before permanent deletion. Some drives do
not support recycling. Cancel if you are unsure.

After a successful deletion the map and counts update immediately.
Recycling may leave free space unchanged. Use Reload to measure it again
or enable automatic rescanning after deletion in Setup.


KNOWN LIMITATIONS
-----------------

The map shows estimated disk usage. File tips can show both logical size
and disk usage. Units from KB to PB use powers of 1024. Ordinary files
are rounded to clusters when the cluster size is available. For sparse
and compressed files SpaceMonger checks the allocated size. Hard links
count once for each directory entry and can inflate the total.

SpaceMonger skips symbolic links and junctions. The scanner counts files
marked for recall on open as zero bytes without opening them. For other
offline, unpinned or recall-on-data-access files, it asks Windows for
local allocation metadata without reading file contents. If that lookup
fails, the map counts zero bytes and can understate local usage.

During a rescan, both trees may occupy memory until the replacement is
ready. If the root cannot be read, the scan fails. If a folder cannot
be fully read or lies more than 128 levels below the root, the result
is incomplete. Click "Skipped" to see up to 4,096 recorded paths. The
count covers directly skipped or interrupted folders. Their descendants
may also be missing.

On a partial whole-drive scan, "Unavailable (estimate)" shows any excess
of used volume space over scanned usage. This can include inaccessible
files, filesystem metadata and changes during the scan. If Windows reports
different free space for the user and the volume, SpaceMonger uses the
user's available space and omits the estimate.


DISTRIBUTION
------------

SpaceMonger is freeware, not crippled or time-limited in any way.  You
can distribute it any way you like.  You can even sell it, but the latest
copy will always be available for free download at SpaceMonger's web page,
so you probably won't be able to get much money for it.  We encourage
users of the program to give away copies to their friends.


WHAT'S NEW
----------

Unreleased changes since 1.4.6
   * Move volume queries off the UI thread, improve scan cancellation and
     keep zoom and visible selection after a failed or canceled rescan.
   * Count local allocation for cloud files when available. Skip opening
     virtual files that would start a download.
   * Keep toolbar commands accessible in narrow windows and refresh
     translated labels after a language change.
   * Fix tooltip timing, positioning across monitors, icon cleanup and
     double-click targeting. Handle invalid settings and dates, offer all
     density choices and show the correct URL when an About link fails.

Between 1.4.5 and 1.4.6 (Safer Deletion and More Reliable Scans)
   * Review the full path and estimated disk usage before deleting an item.
     Folder totals and counts now update even with automatic rescanning off.
   * Keep the previous map after a canceled or failed rescan. Recover from
     allocation failures during scan startup, traversal and final sorting.
   * Show TB and PB, preserve filename case and distinguish file size from
     estimated disk usage. Fix quota accounting and large-volume layouts.
   * Show drive letters immediately while Windows loads names and icons.
     Avoid a second recursive sort after scanning.
   * Keep unsaved settings when changing languages, improve French labels
     and keep selection, toolbar and context menu actions in sync.

Between 1.4.4 and 1.4.5 (High-DPI 4K Support, Unicode UI & Performance)
   * Full Per-Monitor V2 High-DPI support for 4K and mixed-DPI displays:
     custom 3D retro toolbar with crisp scaled icons and labels, scaled
     treemap fonts, folder headers, borders, and hit-testing, scaled scan
     animation, DPI-aware tooltips and drive picker, and multi-monitor
     window/tooltip clamping.
   * New UI Scale setting (100% (Default), 110%, 125%, 150%, 175%) in
     Setup with live rescaling.
   * Full Unicode UI migration across paths, dialogs, tooltips, and treemap
     labels, including automatic fallback fonts for non-Latin scripts.
   * Major scan and 4K rendering performance improvements: incremental
     live-scan size propagation, batched tree updates, large-fetch NTFS
     enumeration, cached offscreen backbuffer, zero-allocation GDI brush
     and clipped-text drawing, and an ASCII font fast-path.
   * Fixed startup failure caused by duplicate dpiAware manifest entries.

Between 1.4.3 and 1.4.4 (Partial Scan Diagnostics)
   * Partial scans now show a compact, clickable notice in the top bar
     with the skipped-folder count and a details list of inaccessible paths.
   * Whole-drive partial scans include an "Unavailable (estimate)"
     treemap block when volume-used space exceeds scanned file space.
   * Updated the About dialog to direct bug reports to the current
     project instead of the original author's address.

Between 1.4.2 and 1.4.3 (Multithreaded Scanner & Live Treemap)
   * New multithreaded scan engine that spreads directory scanning across
     CPU cores, dramatically speeding up scans of large drives.
   * The treemap now builds live on screen while a scan is running, so
     you can watch the map take shape in real time instead of staring
     at a progress bar.
   * All treemap rendering is now double-buffered, eliminating flicker
     during scans, window resizing, selection, and mouse rollover.
   * Smoother and more truthful scan progress bar.
   * The treemap layout engine was extracted into a standalone,
     unit-tested module, making layout behavior verifiable for tricky
     geometries and degenerate window sizes.
   * Fixed an intermittent race condition that could make a scan hang
     forever just as it finished.
   * Fixed cloud-placeholder folders (OneDrive, Dropbox, Google Drive)
     being silently omitted from scan results; symbolic links and
     junctions are still correctly excluded.
   * Fixed a memory bug that could corrupt a file or folder name shown
     in the treemap after a completed scan.
   * Keep the window responsive during scan shutdown. Pending filesystem
     calls can delay completion on unresponsive network drives.
   * Scans now abort cleanly when the system runs out of memory instead
     of silently dropping folders from the results.
   * Reduced scanner memory overhead on drives with many small folders.
   * Added Per-Monitor V2 DPI awareness, so the app renders sharply on
     high-DPI and mixed-DPI monitor setups.
   * Scan progress dialog now displays UNC network paths correctly.
   * Declared Windows compatibility (7 through 11) in the manifest and
     fixed toolbar button flicker during scans.

Between 1.4.1 and 1.4.2
   * Fixed delete command enablement and added a defensive delete-policy guard.
   * Improved long-path support for the application manifest and shell file operations.
   * Fixed radix-sort bucket initialization and allocator size-overflow handling.
   * Raised the documented CMake baseline to match the current preset format.
   * Hardened tooltip text retrieval for empty, null, and truncated buffers.

Between 1.4.0 and 1.4.1 (Modernization Update)
   * Maintained and modernized by Johnny J. Andersen - Anderki.dk.
   * Replaced legacy VC6 build system with modern CMake and Visual Studio 2022 support.
   * Upgraded filesystem scanner to use Unicode APIs, enabling support for modern Windows Long Paths (>260 characters).
   * Improved handling for modern Windows Reparse Points. Cloud placeholders (like OneDrive, Dropbox, Google Drive) and symlinks are handled to avoid known recursion and disk-usage inflation problems.
   * Fixed a 20-year-old bug where the UI would sometimes display incorrect file paths in tooltips due to an intermediate array sorting error.
   * Optimized scanning memory management with an arena allocator and adaptive sorting to reduce overhead on large modern drives.
   * Eradicated unsafe C-style string formatting to prevent buffer overflows.
   * Added GitHub Actions CI workflow and unit tests.

Between 1.3.5 and 1.4.0
   * Internals rewritten to support multiple foreign langauges.
     Currently foreign language support exists for British English,
     American English, and French (possibly with grammar errors).
   * Supports popup info-tips that can display the full filename, the
     icon, the date, size, and attributes of any file or folder.
   * Supports popup name-tips that prevent names from being obscured
     by not having enough space to display them.
   * Open dialog box now uses large icons.
   * Includes rollover boxes that highlight the current folder.
   * Files display their sizes and dates if there is enough room.
   * Option to save the current window position.
   * Fixed zero-size bug that caused divide-by-zero errors with some
     Audio CD disks.
   * Minor changes to color palette to handle rollover boxes.
   * Support for Windows Property dialog box.
   * Numerous other bug fixes.
   * Support for Windows NT junction points.

Between 1.3.4 and 1.3.5
   * Toolbar buttons gray out when you can't use them.
   * Setup option to disable the "Delete" button.
   * Fixed size-computation routine that was oversizing
      files on some systems.
   * Double-clicking on files runs or opens them; double-clicking
      on folders zooms in on them.
   * Scanning now includes a percent bar so you can tell how
      long it's taking.

Between 1.3.0 and 1.3.4
   * Major speed improvements using new memory manager subsystem.
      Runs twice as fast and uses half the memory of 1.3.0.
   * Better display of free space information.
   * Right-click opens a pop-up menu of options.
   * Double-click zooms in on a folder.
   * Few minor bug-fixes.
   * Replaced old "Scanning..." window with a better one.

Between 1.2.0 and 1.3.0
   * Added the Setup button with a whole bunch of new options.
   * Internal bug-fixes to scanning routine.

Between 1.0.2 and 1.2.0
   * Lots of stuff.  1.1.0 was never released.  New buttons,
      new look, better code.  Replaced most of what's under
      the hood.
   * 1.2.0 was released for private use only.

Between 1.0.0 and 1.0.2
   * Miscellaneous bug fixes.
   * Added "Zoom In" and "Zoom Out" buttons.
   * Added "Run or Open" and "Delete" buttons.


COPYRIGHT AND CONTACT INFORMATION
---------------------------------

SpaceMonger is Copyright (C) 1998, 1999, and 2000 by Sean Werkema.
Modernized and maintained since 2026 by Johnny J. Andersen.

Questions, bug reports, and feature requests for the modernized
releases are welcome at:

    https://andedammen.dk/spacemonger
    https://github.com/Daduck/spacemonger
