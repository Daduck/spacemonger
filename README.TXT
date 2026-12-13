
SpaceMonger Version 1.4.6
-------------------------


INTRODUCTION
------------

SpaceMonger is a free tool for keeping track of the disk space on your
computer.  Instead of viewing your disk as unhelpful little icons or
pie charts, you see a single picture that shows you at a glance how
much space every file and folder are using.

The latest version of SpaceMonger is always available at its web page:

    https://andedammen.dk/spacemonger


SYSTEM REQUIREMENTS
-------------------

SpaceMonger 1.4.6 is optimized for modern Windows environments. It is intended
to run on Windows 10, Windows 11, and modern Windows Server editions.
Because it is a native C++ MFC application, it has virtually zero dependencies
and remains incredibly lightweight. Any PC capable of running Windows today
has more than enough memory and CPU power to run SpaceMonger efficiently.


INSTALLATION
------------

Download the standalone SpaceMonger.exe for your Windows architecture.
No installer, archive, or accompanying files are required. Save the executable
in a folder of your choice. Release notes are available on the website.

Double-click on it to run it.


KNOWN LIMITATIONS
-----------------

SpaceMonger is designed for extreme scanning speed. Because of this, it relies on fast directory-index queries rather than opening individual files.

As a trade-off, SpaceMonger does not track Windows Hard Links. If a file is hard-linked in multiple directories, it will appear as a full copy in each location, and its disk space will be over-counted. Directory Junctions, Symlinks, Sparse Files, and Cloud Placeholders have dedicated handling to avoid known modern Windows scan and size-accounting problems.

Canceling a scan keeps the previous map. During a rescan, both trees may
occupy memory until the replacement is ready. A failed root scan is reported
as an error. If some directories cannot be
fully enumerated (for example, access is denied or nesting exceeds the
scanner's 128-level limit), the result is marked incomplete and its totals
may be understated. Skipped-directory counts describe directly skipped or
interrupted directories, not every descendant they may contain. For a partial
scan of an entire drive, the treemap also includes an "Unavailable (estimate)"
block for the positive difference between volume-used space and scanned file
space. This is an accounting estimate: it can include inaccessible content,
filesystem metadata, and changes made while the scan was running.
When Windows reports different free space for the user and the volume,
SpaceMonger uses the caller's available space and omits this estimate.
File tooltips distinguish logical size from estimated disk usage. The map
uses disk usage. Units from KB to PB use powers of 1024.


FIRST-TIME INSTRUCTIONS
-----------------------

SpaceMonger is not a hard program to use.  In fact, you probably won't
need any instructions.  But for those of you who like to read, here are
some first-time instructions:

When you first open SpaceMonger, you will initially be presented with a
blank window.  Click "Open".  Click on a drive, like drive "C", and hit
"OK".  Wait patiently while the program collects statistics on your
drive.  My, don't you have a lot of files!

SpaceMonger will show you the contents of your drive as little
rectangles.  The larger the rectangle, the more space something is taking
up.  Rectangles that have other rectangles in them are folders.
Rectangles with no other rectangles in them are files. Colors are used
to show how deeply the files and folders are nested.

You can get more information on a given folder by clicking on its title
and then clicking "Zoom In" (or by double-clicking on its title).  The
window will change to show a larger, more detailed view of the folder
and its files.  You can zoom in as many times as you want. "Zoom Out"
will take you back out (up) by one folder.  "Zoom Full" will take you
all the way back to show the whole drive.

If you see a file or folder you want to delete, click it to select it
and hit "Delete". Check the full path and estimated disk usage before
confirming. SpaceMonger asks Windows to use the Recycle Bin and to warn
before permanent deletion. Cancel if you are unsure. After a successful
deletion the map and counts update immediately. Recycling may leave free
space unchanged. Use Reload to measure the drive again, or enable automatic
rescanning after deletion in Setup.

DISCLAIMER: If you don't know what something is, DON'T DELETE IT.
   Deleting things at random is a good way to break your programs or
   Windows itself or worse.  'Nuff said.

If you click the "Setup" button, you can change some aesthetic things
about the program.  You can't damage anything with the Setup dialog box,
so feel free to try various options until you like how SpaceMonger looks
and feels.

In addition, you can right-click on a folder or a file to bring up a
context-sensitive menu of options that are identical to those on the
toolbar.  This may be more efficient for some users.

If you double-click on a folder, SpaceMonger will zoom in on it.  If you
double-click on a file (either a program or a document), SpaceMonger
will attempt to run it or open it, whichever is suitable.


DISTRIBUTION
------------

SpaceMonger is freeware, not crippled or time-limited in any way.  You
can distribute it any way you like.  You can even sell it, but the latest
copy will always be available for free download at SpaceMonger's web page,
so you probably won't be able to get much money for it.  We encourage
users of the program to give away copies to their friends.


WHAT'S NEW
----------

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
   * Cancelling a scan is now immediate, even on unresponsive network
     drives, and the window stays responsive while the scan shuts down.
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

