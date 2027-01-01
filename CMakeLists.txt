cmake_minimum_required(VERSION 3.25)

project(SpaceMonger VERSION 1.4.7 LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT MSVC)
  message(FATAL_ERROR "SpaceMonger is a Win32 MFC application and currently requires MSVC.")
endif()

get_filename_component(_msvc_cl_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
get_filename_component(_msvc_host_dir "${_msvc_cl_dir}" DIRECTORY)
get_filename_component(_msvc_bin_dir "${_msvc_host_dir}" DIRECTORY)
get_filename_component(_msvc_tool_dir "${_msvc_bin_dir}" DIRECTORY)
if(NOT EXISTS "${_msvc_tool_dir}/ATLMFC/include/afxwin.h")
  message(FATAL_ERROR
    "MFC headers were not found for the selected MSVC toolset. "
    "Install the Visual Studio component 'C++ MFC for latest v143 build tools (x86 & x64)' "
    "or 'C++ MFC for latest v143 build tools (ARM64/ARM64EC)'."
  )
endif()

enable_testing()

set(SPACEMONGER_SOURCES
  AboutDialog.cpp
  ScanDetailsDialog.cpp
  ScanAccounting.h
  AsyncScanEngine.cpp
  DriveDialog.cpp
  DiskUsage.cpp
  Folder.cpp
  FolderEntryArrays.cpp
  FolderTree.cpp
  FolderView.cpp
  Freedoc.cpp
  Freeview.cpp
  lang_en.cpp
  lang_fr.cpp
  Mainfrm.cpp
  PathUtil.cpp
  SetupDlg.cpp
  SpaceMonger.cpp
  StdAfx.cpp
  TipWnd.cpp
  TreemapLayout.cpp
  SpaceMonger.rc
  SpaceMonger.manifest
)

# Build the integration harness with the same MFC, resources and manifest as the app.
# Keep the standalone unit tests independent of MFC.
add_executable(SpaceMonger WIN32 ${SPACEMONGER_SOURCES})
add_executable(App_test tests/App_test.cpp ${SPACEMONGER_SOURCES})
set_source_files_properties(PathUtil.cpp PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
set_source_files_properties(AsyncScanEngine.cpp PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
set_source_files_properties(Folder.cpp PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
set_source_files_properties(TreemapLayout.cpp PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
foreach(app IN ITEMS SpaceMonger App_test)
  set_property(TARGET ${app} PROPERTY VS_GLOBAL_UseOfMfc "Static")
  # SpaceMonger.manifest declares DPI awareness itself. With UseOfMfc=Static,
  # MSBuild defaults EnableDpiAwareness on and merges its own dpiaware.manifest,
  # adding a second <dpiAware> element that makes Windows refuse to start the
  # app ("side-by-side configuration is incorrect").
  set_property(TARGET ${app} PROPERTY VS_DPI_AWARE "OFF")
  target_include_directories(${app} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_compile_definitions(${app} PRIVATE WIN32 _WINDOWS UNICODE _UNICODE)
  target_compile_options(${app} PRIVATE /W3 /EHsc /utf-8)
  target_link_libraries(${app} PRIVATE msimg32)
  target_precompile_headers(${app} PRIVATE Stdafx.h)
  set_target_properties(${app} PROPERTIES
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
  )
endforeach()

foreach(scenario IN ITEMS deletion settings resize counters cancel commit drives navigation about)
  add_test(NAME App_${scenario} COMMAND App_test ${scenario})
  set_tests_properties(App_${scenario} PROPERTIES TIMEOUT 20 LABELS integration RUN_SERIAL TRUE)
endforeach()

add_executable(DiskUsage_test
  tests/DiskUsage_test.cpp
  DiskUsage.cpp
  DiskUsage.h
)
target_include_directories(DiskUsage_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(DiskUsage_test PRIVATE WIN32 _WINDOWS UNICODE _UNICODE)
target_compile_options(DiskUsage_test PRIVATE /W3 /EHsc)
set_target_properties(DiskUsage_test PROPERTIES
  MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
)
add_test(NAME DiskUsage_test COMMAND DiskUsage_test)

add_executable(PathUtil_test
  tests/PathUtil_test.cpp
  PathUtil.cpp
  PathUtil.h
)
target_include_directories(PathUtil_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(PathUtil_test PRIVATE WIN32 _WINDOWS UNICODE _UNICODE)
target_compile_options(PathUtil_test PRIVATE /W3 /EHsc)
set_target_properties(PathUtil_test PROPERTIES
  MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
)
add_test(NAME PathUtil_test COMMAND PathUtil_test)

add_executable(StringArena_test
  tests/StringArena_test.cpp
  StringArena.h
)
target_include_directories(StringArena_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(StringArena_test PRIVATE WIN32 _WINDOWS UNICODE _UNICODE)
target_compile_options(StringArena_test PRIVATE /W3 /EHsc)
set_target_properties(StringArena_test PROPERTIES
  MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
)
add_test(NAME StringArena_test COMMAND StringArena_test)

add_executable(FolderEntryArrays_test
  tests/FolderEntryArrays_test.cpp
  FolderEntryArrays.cpp
  FolderEntryArrays.h
)
target_include_directories(FolderEntryArrays_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(FolderEntryArrays_test PRIVATE WIN32 _WINDOWS UNICODE _UNICODE)
target_compile_options(FolderEntryArrays_test PRIVATE /W3 /EHsc)
set_target_properties(FolderEntryArrays_test PROPERTIES
  MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
)
add_test(NAME FolderEntryArrays_test COMMAND FolderEntryArrays_test)

add_executable(CommandPolicy_test
  tests/CommandPolicy_test.cpp
)
target_include_directories(CommandPolicy_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(CommandPolicy_test PRIVATE WIN32 _WINDOWS UNICODE _UNICODE)
target_compile_options(CommandPolicy_test PRIVATE /W3 /EHsc)
set_target_properties(CommandPolicy_test PROPERTIES
  MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
)
add_test(NAME CommandPolicy_test COMMAND CommandPolicy_test)

add_executable(FolderSort_test
  tests/FolderSort_test.cpp
)
target_include_directories(FolderSort_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(FolderSort_test PRIVATE WIN32 _WINDOWS UNICODE _UNICODE)
target_compile_options(FolderSort_test PRIVATE /W3 /EHsc)
set_target_properties(FolderSort_test PROPERTIES
  MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
)
add_test(NAME FolderSort_test COMMAND FolderSort_test)

add_executable(TipWndText_test
  tests/TipWndText_test.cpp
  TipWndText.h
)
target_include_directories(TipWndText_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(TipWndText_test PRIVATE WIN32 _WINDOWS UNICODE _UNICODE)
target_compile_options(TipWndText_test PRIVATE /W3 /EHsc)
set_target_properties(TipWndText_test PROPERTIES
  MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
)
add_test(NAME TipWndText_test COMMAND TipWndText_test)

add_executable(UnicodeFontFallback_test
  tests/UnicodeFontFallback_test.cpp
  UnicodeFontFallback.h
)
target_include_directories(UnicodeFontFallback_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(UnicodeFontFallback_test PRIVATE WIN32 _WINDOWS UNICODE _UNICODE)
target_compile_options(UnicodeFontFallback_test PRIVATE /W3 /EHsc)
target_link_libraries(UnicodeFontFallback_test PRIVATE gdi32)
set_target_properties(UnicodeFontFallback_test PROPERTIES
  MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
)
add_test(NAME UnicodeFontFallback_test COMMAND UnicodeFontFallback_test)

add_executable(ScanNotice_test
  tests/ScanNotice_test.cpp
  ScanNotice.h
)
target_include_directories(ScanNotice_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(ScanNotice_test PRIVATE WIN32 _WINDOWS UNICODE _UNICODE)
target_compile_options(ScanNotice_test PRIVATE /W3 /EHsc)
set_target_properties(ScanNotice_test PROPERTIES
  MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
)
add_test(NAME ScanNotice_test COMMAND ScanNotice_test)

add_executable(ScanAccounting_test
  tests/ScanAccounting_test.cpp
  ScanAccounting.h
)
target_include_directories(ScanAccounting_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(ScanAccounting_test PRIVATE WIN32 _WINDOWS UNICODE _UNICODE)
target_compile_options(ScanAccounting_test PRIVATE /W3 /EHsc)
set_target_properties(ScanAccounting_test PROPERTIES
  MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
)
add_test(NAME ScanAccounting_test COMMAND ScanAccounting_test)

add_executable(AsyncScan_test
  tests/AsyncScan_test.cpp
  AsyncScanEngine.cpp
  AsyncScanEngine.h
  TreemapLayout.cpp
  TreemapLayout.h
  DiskUsage.cpp
  DiskUsage.h
  PathUtil.cpp
  PathUtil.h
  FolderEntryArrays.cpp
  FolderEntryArrays.h
  Folder.cpp
  Folder.h
)
target_include_directories(AsyncScan_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(AsyncScan_test PRIVATE WIN32 _WINDOWS UNICODE _UNICODE)
target_compile_options(AsyncScan_test PRIVATE /W3 /EHsc)
set_target_properties(AsyncScan_test PROPERTIES
  MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
)
add_test(NAME AsyncScan_test COMMAND AsyncScan_test)
add_test(NAME Scan_startup_failure COMMAND AsyncScan_test startup)
add_test(NAME Scan_finalize_failure COMMAND AsyncScan_test finalize)
add_test(NAME Scan_worker_failure COMMAND AsyncScan_test worker)
set_tests_properties(Scan_startup_failure Scan_finalize_failure Scan_worker_failure PROPERTIES TIMEOUT 20)

# Opt-in benchmark: built explicitly and never registered with CTest or the app.
add_executable(AsyncScan_benchmark EXCLUDE_FROM_ALL
  tests/AsyncScan_benchmark.cpp
  AsyncScanEngine.cpp
  AsyncScanEngine.h
  TreemapLayout.cpp
  TreemapLayout.h
  DiskUsage.cpp
  DiskUsage.h
  PathUtil.cpp
  PathUtil.h
  FolderEntryArrays.cpp
  FolderEntryArrays.h
  Folder.cpp
  Folder.h
)
target_include_directories(AsyncScan_benchmark PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(AsyncScan_benchmark PRIVATE WIN32 _WINDOWS UNICODE _UNICODE ASYNC_SCAN_BENCHMARK)
target_compile_options(AsyncScan_benchmark PRIVATE /W3 /EHsc)
set_target_properties(AsyncScan_benchmark PROPERTIES
  MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
)

add_executable(Treemap_test
  tests/Treemap_test.cpp
  TreemapLayout.cpp
  TreemapLayout.h
  Folder.cpp
  Folder.h
  FolderEntryArrays.cpp
  FolderEntryArrays.h
  PathUtil.cpp
  PathUtil.h
  DiskUsage.cpp
  DiskUsage.h
)
target_include_directories(Treemap_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(Treemap_test PRIVATE WIN32 _WINDOWS UNICODE _UNICODE)
target_compile_options(Treemap_test PRIVATE /W3 /EHsc)
set_target_properties(Treemap_test PROPERTIES
  MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
)
add_test(NAME Treemap_test COMMAND Treemap_test)

add_executable(DpiUtil_test
  tests/DpiUtil_test.cpp
  DpiUtil.h
)
target_include_directories(DpiUtil_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(DpiUtil_test PRIVATE WIN32 _WINDOWS UNICODE _UNICODE)
target_compile_options(DpiUtil_test PRIVATE /W3 /EHsc)
target_link_libraries(DpiUtil_test PRIVATE gdi32 user32)
set_target_properties(DpiUtil_test PROPERTIES
  MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
)
add_test(NAME DpiUtil_test COMMAND DpiUtil_test)

add_executable(ToolbarLayout_test
  tests/ToolbarLayout_test.cpp
  ToolbarLayout.h
  DpiUtil.h
)
target_include_directories(ToolbarLayout_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(ToolbarLayout_test PRIVATE WIN32 _WINDOWS UNICODE _UNICODE)
target_compile_options(ToolbarLayout_test PRIVATE /W3 /EHsc /utf-8)
target_link_libraries(ToolbarLayout_test PRIVATE gdi32 user32)
set_target_properties(ToolbarLayout_test PROPERTIES
  MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
)
add_test(NAME ToolbarLayout_test COMMAND ToolbarLayout_test)

# Bound concurrency regressions in CI as well as local CTest runs.
set_tests_properties(AsyncScan_test DiskUsage_test PROPERTIES TIMEOUT 60)
