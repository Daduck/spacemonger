#include "../AsyncScanEngine.h"
#include "../FolderTree.h"
#include "../DiskUsage.h"
#include "../PathUtil.h"

#include <windows.h>
#include <stdio.h>
#include <string>
#include <new>
#include <cstdlib>
#include <crtdbg.h>
#include <aclapi.h>
#pragma comment(lib, "advapi32.lib")

// Caller-thread sweeps and one targeted failure during worker child creation.
static std::atomic<bool> failWorkerFolder{false};
static const DWORD testThread = GetCurrentThreadId();
static thread_local int allocationsBeforeFailure = -1;
static thread_local bool allocationFailed = false;
void* operator new(size_t size)
{
	if (size == sizeof(CFolder) && GetCurrentThreadId() != testThread && failWorkerFolder.exchange(false))
		throw std::bad_alloc();
	if (allocationsBeforeFailure == 0) {
		allocationsBeforeFailure = -1;
		allocationFailed = true;
		throw std::bad_alloc();
	}
	if (allocationsBeforeFailure > 0) --allocationsBeforeFailure;
	if (void* result = std::malloc(size == 0 ? 1 : size)) return result;
	throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }

#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			fprintf(stderr, "CHECK failed: %s at %s:%d\n", #condition, __FILE__, __LINE__); \
			return 0; \
		} \
	} while (0)

static std::wstring CreateTempTestDirectory()
{
	wchar_t tempPath[MAX_PATH];
	GetTempPathW(MAX_PATH, tempPath);
	wchar_t uniqueName[MAX_PATH];
	GetTempFileNameW(tempPath, L"SMT", 0, uniqueName);
	DeleteFileW(uniqueName);
	CreateDirectoryW(uniqueName, NULL);
	return std::wstring(uniqueName);
}

static void DeleteTestDirectory(const std::wstring& path)
{
	std::wstring searchPath = path + L"\\*.*";
	WIN32_FIND_DATAW fd;
	HANDLE h = FindFirstFileW(searchPath.c_str(), &fd);
	if (h != INVALID_HANDLE_VALUE) {
		do {
			if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0)
				continue;
			std::wstring childPath = path + L"\\" + fd.cFileName;
			if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
				DeleteTestDirectory(childPath);
			} else {
				DeleteFileW(childPath.c_str());
			}
		} while (FindNextFileW(h, &fd));
		FindClose(h);
	}
	RemoveDirectoryW(path.c_str());
}

static void CreateDummyFile(const std::wstring& filePath, size_t sizeBytes)
{
	HANDLE hFile = CreateFileW(filePath.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	if (hFile != INVALID_HANDLE_VALUE) {
		if (sizeBytes > 0) {
			std::vector<char> buffer(sizeBytes, 'A');
			DWORD written = 0;
			WriteFile(hFile, buffer.data(), (DWORD)buffer.size(), &written, NULL);
		}
		CloseHandle(hFile);
	}
}

// Exercise timing-sensitive boundaries without relying on remote storage.
struct AsyncScanTestAccess {
	static int test_pending_root_at_stop()
	{
		AsyncScanEngine engine;
		engine.m_taskQueue.emplace(nullptr, L"", 0);
		engine.m_pendingTasks.store(1);
		engine.m_activeWorkers.store(1);
		engine.RequestStop();
		engine.WorkerThread(0);
		CHECK(engine.m_pendingTasks.load() == 0 && engine.m_taskQueue.empty());
		CHECK(engine.IsFinished() && !engine.IsCancelled());
		return 1;
	}

	static int test_error_precedence()
	{
		AsyncScanEngine cancelled;
		cancelled.Cancel();
		cancelled.RecordScanError(ERROR_OPERATION_ABORTED, true, L"root");
		auto progress = cancelled.GetProgress();
		CHECK(progress.isCancelled && !progress.isFailed);
		CHECK(!progress.skippedDirectories && progress.firstError == ERROR_SUCCESS);

		AsyncScanEngine failed;
		failed.RecordScanError(ERROR_ACCESS_DENIED, false, L"child");
		CHECK(failed.GetProgress().firstError == ERROR_ACCESS_DENIED);
		failed.Abort(ERROR_NOT_ENOUGH_MEMORY);
		progress = failed.GetProgress();
		CHECK(progress.isFailed && !progress.isCancelled);
		CHECK(progress.firstError == ERROR_NOT_ENOUGH_MEMORY);
		return 1;
	}

	enum class StopWhen { ReadPending, BeforeRead, FatalError };

	static int test_blocked_root(StopWhen when)
	{
		// Only replace FindFirstFileExW. A synchronous read on an empty local
		// pipe must be interrupted by the engine's real CancelSynchronousIo.
		HANDLE reader{}, writer{};
		CHECK(CreatePipe(&reader, &writer, nullptr, 0));
		std::atomic<bool> entered{false}, allowRead{when == StopWhen::ReadPending};
		DWORD readError = ERROR_SUCCESS;
		AsyncScanEngine engine;
		engine.m_rootLookup = [&](LPCWSTR, WIN32_FIND_DATAW*) -> HANDLE {
			entered.store(true);
			const auto timeout = GetTickCount64() + 5000;
			while (!allowRead.load() && GetTickCount64() < timeout) Sleep(1);
			char byte;
			DWORD count = 0;
			if (!ReadFile(reader, &byte, 1, &count, nullptr)) readError = GetLastError();
			SetLastError(readError);
			return INVALID_HANDLE_VALUE;
		};
		if (!engine.StartScan(L"root", 0, false, 1)) {
			CloseHandle(writer);
			CloseHandle(reader);
			CHECK(false);
		}

		// If cancellation regresses, closing the writer unblocks the read with
		// ERROR_BROKEN_PIPE instead of hanging the test or reporting success.
		std::atomic<bool> joined{false};
		std::thread watchdog([&] {
			const auto timeout = GetTickCount64() + 5000;
			while (!joined.load() && GetTickCount64() < timeout) Sleep(2);
			CloseHandle(writer);
		});
		const auto deadline = GetTickCount64() + 3000;
		while (!entered.load() && GetTickCount64() < deadline) Sleep(1);
		BOOL pending = FALSE;
		if (when == StopWhen::ReadPending) {
			while (GetTickCount64() < deadline &&
				GetThreadIOPendingFlag(engine.m_workers.front().native_handle(), &pending) && !pending)
				Sleep(1);
		}
		if (when == StopWhen::FatalError) engine.Abort(ERROR_NOT_ENOUGH_MEMORY);
		else engine.Cancel();
		// In the ordinary pending-I/O case, Cancel itself must release the
		// worker before the UI calls WaitForCompletion.
		const bool stopped = when != StopWhen::ReadPending ||
			WaitForSingleObject(engine.m_workers.front().native_handle(), 1500) == WAIT_OBJECT_0;
		// Simulate reaching ReadFile just after the caller cancelled or a
		// different worker aborted. No second Cancel is issued by the test.
		allowRead.store(true);
		engine.WaitForCompletion();
		joined.store(true);
		watchdog.join();
		CloseHandle(reader);

		CHECK(when != StopWhen::ReadPending || (pending && stopped));
		CHECK(entered.load() && readError == ERROR_OPERATION_ABORTED);
		CHECK(engine.IsFinished() && !engine.IsScanning());
		const auto progress = engine.GetProgress();
		CHECK(!progress.isComplete && !progress.isPartial && !progress.skippedDirectories);
		CHECK(engine.GetSkippedDirectories().empty());
		if (when == StopWhen::FatalError) {
			CHECK(progress.isFailed && !progress.isCancelled);
			CHECK(progress.firstError == ERROR_NOT_ENOUGH_MEMORY);
		} else {
			CHECK(progress.isCancelled && !progress.isFailed);
			CHECK(progress.firstError == ERROR_SUCCESS);
		}
		CStringArena arena;
		CHECK(!engine.DetachResult(arena));
		return 1;
	}
};

static int test_volume_scan_and_early_stop()
{
	const auto dir = CreateTempTestDirectory();
	const auto child = dir + L"\\child";
	const auto file = child + L"\\data";
	CHECK(CreateDirectoryW(child.c_str(), nullptr));
	CreateDummyFile(file, 100);
	WIN32_FILE_ATTRIBUTE_DATA fileInfo{}, childInfo{};
	CHECK(GetFileAttributesExW(file.c_str(), GetFileExInfoStandard, &fileInfo));
	CHECK(GetFileAttributesExW(child.c_str(), GetFileExInfoStandard, &childInfo));
	const auto path = PathUtil::EnsureTrailingBackslash(PathUtil::PrepareLongPath(dir));
	AsyncScanEngine engine;
	CHECK(engine.StartVolumeScan(path, 2));
	engine.RequestStop();
	engine.WaitForCompletion();
	const auto p = engine.GetProgress();
	CHECK(p.isComplete && p.numFiles == 1 && p.numFolders == 1);
	CHECK(p.volume.clusterSize > 0 && p.volume.totalSpace > 0);
	CHECK(p.volume.usedSpace + p.volume.freeSpace == p.volume.totalSpace);
	CHECK(!p.volume.isVolumeRoot);
	CStringArena arena;
	std::unique_ptr<CFolder> root(engine.DetachResult(arena));
	CHECK(root && root->cur == 1 && root->children[0] && root->children[0]->cur == 1);
	const auto matchesTime = [](ui64 value, const FILETIME& time) {
		return (DWORD)value == time.dwLowDateTime && (DWORD)(value >> 32) == time.dwHighDateTime;
	};
	CHECK(matchesTime(root->times[0], childInfo.ftLastWriteTime));
	CHECK(matchesTime(root->children[0]->times[0], fileInfo.ftLastWriteTime));

	CHECK(engine.StartScan(path, 0, false, 1));
	engine.WaitForCompletion();
	CHECK(engine.GetProgress().isComplete && !engine.GetProgress().volume.totalSpace);
	DeleteTestDirectory(dir);
	return 1;
}

static int test_async_scan_directory_tree()
{
	std::wstring tempDir = CreateTempTestDirectory();

	// Create structure:
	// tempDir/
	//   file1.txt (100 bytes)
	//   file2.txt (200 bytes)
	//   sub1/
	//     file3.txt (300 bytes)
	//     sub2/
	//       file4.txt (400 bytes)
	CreateDummyFile(tempDir + L"\\file1.txt", 100);
	CreateDummyFile(tempDir + L"\\file2.txt", 200);

	std::wstring sub1 = tempDir + L"\\sub1";
	CreateDirectoryW(sub1.c_str(), NULL);
	CreateDummyFile(sub1 + L"\\file3.txt", 300);

	std::wstring sub2 = sub1 + L"\\sub2";
	CreateDirectoryW(sub2.c_str(), NULL);
	CreateDummyFile(sub2 + L"\\file4.txt", 400);

	AsyncScanEngine engine;
	std::wstring preparedPath = PathUtil::PrepareLongPath(tempDir);
	preparedPath = PathUtil::EnsureTrailingBackslash(preparedPath);

	CHECK(engine.StartScan(preparedPath, 0, false, 4));
	engine.WaitForCompletion();

	CHECK(!engine.IsCancelled());
	ScanProgress progress = engine.GetProgress();
	CHECK(progress.isComplete);
	CHECK(progress.numFiles == 4);
	CHECK(progress.numFolders == 2);

	CStringArena targetArena;
	CFolder* root = engine.DetachResult(targetArena);
	CHECK(root != NULL);
	CHECK(root->cur >= 2); // file1, file2, sub1
	CHECK(root->SizeTotal() == 1000);
	CHECK(root->SizeSub() == 700); // sub1 (file3: 300 + sub2/file4: 400)
	CHECK(root->SizeFiles() == 300); // file1: 100 + file2: 200

	delete root;
	DeleteTestDirectory(tempDir);
	return 1;
}

static int test_async_scan_preserves_unicode_names()
{
	std::wstring tempDir = CreateTempTestDirectory();
	std::wstring scanRoot = tempDir + L"\\\u8A66\u9A13";
	const std::wstring folderName = L"\u4F8B\u5916\u30D5\u30A9\u30EB\u30C0";
	const std::wstring rootFileName = L"\u6587\u4EF6-\u03A9.txt";
	const std::wstring nestedFileName = L"\u30C6\u30B9\u30C8-\u0416.bin";
	CHECK(CreateDirectoryW(scanRoot.c_str(), nullptr));
	std::wstring folderPath = scanRoot + L"\\" + folderName;
	CHECK(CreateDirectoryW(folderPath.c_str(), nullptr));
	CreateDummyFile(scanRoot + L"\\" + rootFileName, 20);
	CreateDummyFile(folderPath + L"\\" + nestedFileName, 30);

	AsyncScanEngine engine;
	std::wstring preparedPath = PathUtil::EnsureTrailingBackslash(PathUtil::PrepareLongPath(scanRoot));
	CHECK(engine.StartScan(preparedPath, 0, false, 2));
	engine.WaitForCompletion();
	ScanProgress progress = engine.GetProgress();
	CHECK(progress.isComplete && progress.numFiles == 2 && progress.numFolders == 1);

	CStringArena targetArena;
	CFolder *root = engine.DetachResult(targetArena);
	CHECK(root != nullptr);
	bool foundRootFile = false;
	bool foundFolder = false;
	for (ui32 i = 0; i < root->cur; ++i) {
		if (wcscmp(root->names[i], rootFileName.c_str()) == 0)
			foundRootFile = true;
		if (wcscmp(root->names[i], folderName.c_str()) == 0) {
			foundFolder = true;
			CFolder *folder = root->children[i];
			CHECK(folder != nullptr && folder->cur == 1);
			CHECK(wcscmp(folder->names[0], nestedFileName.c_str()) == 0);
		}
	}
	delete root;
	DeleteTestDirectory(tempDir);
	CHECK(foundRootFile && foundFolder);
	return 1;
}

static int test_async_scan_cancellation()
{
	std::wstring tempDir = CreateTempTestDirectory();
	for (int i = 0; i < 20; ++i) {
		std::wstring sub = tempDir + L"\\dir" + std::to_wstring(i);
		CreateDirectoryW(sub.c_str(), NULL);
		CreateDummyFile(sub + L"\\file.txt", 50);
	}

	AsyncScanEngine engine;
	std::wstring preparedPath = PathUtil::PrepareLongPath(tempDir);
	preparedPath = PathUtil::EnsureTrailingBackslash(preparedPath);

	CHECK(engine.StartScan(preparedPath, 4095, true, 2));
	engine.Cancel();
	engine.WaitForCompletion();

	CHECK(engine.IsCancelled());

	CStringArena targetArena;
	CFolder* root = engine.DetachResult(targetArena);
	CHECK(root == NULL);

	DeleteTestDirectory(tempDir);
	return 1;
}

static int test_async_scan_rescan_after_cancel()
{
	// Regression test: a cancelled scan must not leave stale tasks or a stranded
	// pending-task counter behind that would corrupt or hang a subsequent scan
	// on the same engine instance.
	std::wstring tempDir = CreateTempTestDirectory();
	for (int i = 0; i < 20; ++i) {
		std::wstring sub = tempDir + L"\\dir" + std::to_wstring(i);
		CreateDirectoryW(sub.c_str(), NULL);
		CreateDummyFile(sub + L"\\file.txt", 50);
	}

	AsyncScanEngine engine;
	std::wstring preparedPath = PathUtil::PrepareLongPath(tempDir);
	preparedPath = PathUtil::EnsureTrailingBackslash(preparedPath);

	CHECK(engine.StartScan(preparedPath, 0, false, 2));
	engine.Cancel();
	engine.WaitForCompletion();
	CHECK(engine.IsCancelled());

	CHECK(engine.StartScan(preparedPath, 0, false, 2));
	engine.WaitForCompletion();
	CHECK(!engine.IsCancelled());

	ScanProgress progress = engine.GetProgress();
	CHECK(progress.isComplete);
	CHECK(progress.numFiles == 20);
	CHECK(progress.numFolders == 20);

	CStringArena targetArena;
	CFolder* root = engine.DetachResult(targetArena);
	CHECK(root != NULL);
	CHECK(root->cur == 20);
	CHECK(root->SizeTotal() == 20 * 50);
	delete root;

	DeleteTestDirectory(tempDir);
	return 1;
}

static int test_async_scan_repeated_shutdown_stress()
{
	// Regression test for the shutdown lost-wakeup: run many quick scans
	// back to back; before the fix, a worker could miss the stop notification
	// and WaitForCompletion's join would hang.
	std::wstring tempDir = CreateTempTestDirectory();
	for (int i = 0; i < 4; ++i) {
		std::wstring sub = tempDir + L"\\sub" + std::to_wstring(i);
		CreateDirectoryW(sub.c_str(), NULL);
		CreateDummyFile(sub + L"\\file.txt", 10);
	}

	std::wstring preparedPath = PathUtil::PrepareLongPath(tempDir);
	preparedPath = PathUtil::EnsureTrailingBackslash(preparedPath);

	for (int i = 0; i < 100; ++i) {
		AsyncScanEngine engine;
		CHECK(engine.StartScan(preparedPath, 0, false, 4));
		engine.WaitForCompletion();
		CHECK(!engine.IsCancelled());
		CHECK(engine.IsFinished());

		CStringArena targetArena;
		CFolder* root = engine.DetachResult(targetArena);
		CHECK(root != NULL);
		CHECK(root->cur == 4);
		delete root;
	}

	DeleteTestDirectory(tempDir);
	return 1;
}

static int test_async_scan_is_scanning_loop_termination()
{
	std::wstring tempDir = CreateTempTestDirectory();
	for (int i = 0; i < 10; ++i) {
		std::wstring sub = tempDir + L"\\sub" + std::to_wstring(i);
		CreateDirectoryW(sub.c_str(), NULL);
		CreateDummyFile(sub + L"\\file.txt", 100);
	}

	AsyncScanEngine engine;
	std::wstring preparedPath = PathUtil::PrepareLongPath(tempDir);
	preparedPath = PathUtil::EnsureTrailingBackslash(preparedPath);

	CHECK(engine.StartScan(preparedPath, 4095, true, 2));

	int loopIterations = 0;
	while (engine.IsScanning()) {
		Sleep(5);
		loopIterations++;
		CHECK(loopIterations < 500); // Must terminate within reasonable time (2.5s)
	}

	engine.WaitForCompletion();
	CHECK(!engine.IsCancelled());

	CStringArena targetArena;
	CFolder* root = engine.DetachResult(targetArena);
	CHECK(root != NULL);
	delete root;

	DeleteTestDirectory(tempDir);
	return 1;
}

static int test_concurrent_live_layout()
{
	std::wstring tempDir = CreateTempTestDirectory();
	for (int i = 0; i < 40; ++i) {
		std::wstring sub = tempDir + L"\\dir" + std::to_wstring(i);
		CreateDirectoryW(sub.c_str(), NULL);
		for (int j = 0; j < 5; ++j) {
			CreateDummyFile(sub + L"\\file" + std::to_wstring(j) + L".txt", 100 + i * 10);
		}
	}

	AsyncScanEngine engine;
	std::wstring preparedPath = PathUtil::PrepareLongPath(tempDir);
	preparedPath = PathUtil::EnsureTrailingBackslash(preparedPath);

	CHECK(engine.StartScan(preparedPath, 0, false, 4));

	TreemapConfig config;
	std::vector<TreemapNode> nodes;
	std::vector<std::wstring> names;
	int liveLayoutCalls = 0;

	while (engine.IsScanning()) {
		engine.GenerateLiveLayout(800, 600, 5000000, 1000000, config, nodes, names);
		liveLayoutCalls++;
		if (!nodes.empty()) {
			for (const auto& n : nodes) {
				CHECK(n.w > 0 && n.h > 0);
				CHECK(n.x >= 0 && n.y >= 0);
			}
		}
		Sleep(2);
	}

	engine.WaitForCompletion();
	CHECK(!engine.IsCancelled());
	CHECK(liveLayoutCalls > 0);

	// Final live layout call after scan completion
	engine.GenerateLiveLayout(800, 600, 5000000, 1000000, config, nodes, names);
	CHECK(!nodes.empty());

	// Live nodes must be self-contained: no pointers back into the live tree.
	for (const auto& n : nodes) {
		CHECK(n.source == nullptr);
		CHECK(n.index == (ui32)-1);
	}

	CStringArena targetArena;
	CFolder* root = engine.DetachResult(targetArena);
	CHECK(root != NULL);
	delete root;

	DeleteTestDirectory(tempDir);
	return 1;
}

static int test_live_layout_nested_folders()
{
	std::wstring tempDir = CreateTempTestDirectory();

	// Structure:
	// tempDir/
	//   rootfile.txt (20,000 bytes)
	//   FolderA/
	//     FolderB/
	//       deepfile.txt (50,000 bytes)
	//   FolderC/
	//     file2.txt (30,000 bytes)

	CreateDummyFile(tempDir + L"\\rootfile.txt", 20000);

	std::wstring folderA = tempDir + L"\\FolderA";
	CreateDirectoryW(folderA.c_str(), NULL);
	std::wstring folderB = folderA + L"\\FolderB";
	CreateDirectoryW(folderB.c_str(), NULL);
	CreateDummyFile(folderB + L"\\deepfile.txt", 50000);

	std::wstring folderC = tempDir + L"\\FolderC";
	CreateDirectoryW(folderC.c_str(), NULL);
	CreateDummyFile(folderC + L"\\file2.txt", 30000);

	AsyncScanEngine engine;
	std::wstring preparedPath = PathUtil::PrepareLongPath(tempDir);
	preparedPath = PathUtil::EnsureTrailingBackslash(preparedPath);

	CHECK(engine.StartScan(preparedPath, 0, false, 2));
	engine.WaitForCompletion();
	CHECK(!engine.IsCancelled());

	TreemapConfig config;
	std::vector<TreemapNode> nodes;
	std::vector<std::wstring> names;
	engine.GenerateLiveLayout(1000, 800, 200000, 50000, config, nodes, names);

	CHECK(!nodes.empty());

	bool foundFolderA = false;
	bool foundFolderB = false;
	bool foundDeepFile = false;
	bool foundFolderC = false;
	bool foundRootFile = false;
	bool foundScanning = false;
	bool foundFreeSpace = false;

	for (const auto& n : nodes) {
		CHECK(n.name != nullptr);
		if (wcscmp(n.name, L"FolderA") == 0) {
			foundFolderA = true;
			CHECK(n.IsFolder());
			CHECK(n.depth == 0);
		}
		if (wcscmp(n.name, L"FolderB") == 0) {
			foundFolderB = true;
			CHECK(n.IsFolder());
			CHECK(n.depth == 1);
		}
		if (wcscmp(n.name, L"deepfile.txt") == 0) {
			foundDeepFile = true;
			CHECK(!n.IsFolder());
			CHECK(n.depth == 2);
		}
		if (wcscmp(n.name, L"FolderC") == 0) {
			foundFolderC = true;
			CHECK(n.IsFolder());
		}
		if (wcscmp(n.name, L"rootfile.txt") == 0) {
			foundRootFile = true;
			CHECK(!n.IsFolder());
		}
		if (wcscmp(n.name, L"<Scanning...>") == 0) {
			foundScanning = true;
		}
		if (wcscmp(n.name, L"<Free Space>") == 0) {
			foundFreeSpace = true;
			CHECK(n.IsSpecial());
		}
	}

	CHECK(foundFolderA);
	CHECK(foundFolderB);
	CHECK(foundDeepFile);
	CHECK(foundFolderC);
	CHECK(foundRootFile);
	CHECK(!foundScanning); // Scanning block is removed
	CHECK(foundFreeSpace);

	CStringArena targetArena;
	CFolder* root = engine.DetachResult(targetArena);
	CHECK(root != NULL);
	delete root;

	DeleteTestDirectory(tempDir);
	return 1;
}

static int test_live_layout_during_active_multilevel_scan()
{
	std::wstring tempDir = CreateTempTestDirectory();

	// Create 30 top-level directories, each with a subfolder and files
	for (int i = 0; i < 30; ++i) {
		std::wstring sub1 = tempDir + L"\\TopDir" + std::to_wstring(i);
		CreateDirectoryW(sub1.c_str(), NULL);
		CreateDummyFile(sub1 + L"\\rootfile.txt", 1000);

		std::wstring sub2 = sub1 + L"\\SubDir" + std::to_wstring(i);
		CreateDirectoryW(sub2.c_str(), NULL);
		for (int j = 0; j < 3; ++j) {
			CreateDummyFile(sub2 + L"\\file" + std::to_wstring(j) + L".txt", 2000);
		}
	}

	AsyncScanEngine engine;
	std::wstring preparedPath = PathUtil::PrepareLongPath(tempDir);
	preparedPath = PathUtil::EnsureTrailingBackslash(preparedPath);

	CHECK(engine.StartScan(preparedPath, 0, false, 4));

	TreemapConfig config;
	std::vector<TreemapNode> nodes;
	std::vector<std::wstring> names;
	bool observedNestedFolderDuringScan = false;
	bool observedChildFileDuringScan = false;

	while (engine.IsScanning()) {
		engine.GenerateLiveLayout(1024, 768, 1000000, 200000, config, nodes, names);
		for (const auto& n : nodes) {
			if (n.IsFolder() && n.depth >= 1) {
				observedNestedFolderDuringScan = true;
			}
			if (!n.IsFolder() && n.depth >= 1) {
				observedChildFileDuringScan = true;
			}
		}
		Sleep(5);
	}

	engine.WaitForCompletion();
	CHECK(!engine.IsCancelled());

	// Must have observed nested folders and files during or immediately upon scan
	engine.GenerateLiveLayout(1024, 768, 1000000, 200000, config, nodes, names);
	for (const auto& n : nodes) {
		if (n.IsFolder() && n.depth >= 1) observedNestedFolderDuringScan = true;
		if (!n.IsFolder() && n.depth >= 1) observedChildFileDuringScan = true;
	}
	CHECK(observedNestedFolderDuringScan);
	CHECK(observedChildFileDuringScan);

	CStringArena targetArena;
	CFolder* root = engine.DetachResult(targetArena);
	CHECK(root != NULL);
	delete root;

	DeleteTestDirectory(tempDir);
	return 1;
}

// Regression test: live layout snapshots must be fully self-contained. Nodes
// once pointed into the engine's tree and string arenas (and a stack-local
// pseudo-root), which left dangling pointers after the engine died - e.g. on
// a cancelled scan. Every name must live in the caller's storage, and the
// snapshot must stay readable after the engine is destroyed.
static int test_live_layout_survives_engine_destruction()
{
	std::wstring tempDir = CreateTempTestDirectory();
	CreateDummyFile(tempDir + L"\\bigfile.dat", 50000);
	std::wstring sub = tempDir + L"\\SubFolder";
	CreateDirectoryW(sub.c_str(), NULL);
	CreateDummyFile(sub + L"\\nested.dat", 30000);

	std::vector<TreemapNode> nodes;
	std::vector<std::wstring> names;

	{
		AsyncScanEngine engine;
		std::wstring preparedPath = PathUtil::PrepareLongPath(tempDir);
		preparedPath = PathUtil::EnsureTrailingBackslash(preparedPath);

		CHECK(engine.StartScan(preparedPath, 0, false, 2));
		engine.WaitForCompletion();
		CHECK(!engine.IsCancelled());

		TreemapConfig config;
		engine.GenerateLiveLayout(1024, 768, 200000, 50000, config, nodes, names);
		CHECK(!nodes.empty());

		// Every named node must point into the caller-owned storage, never
		// into engine-owned memory.
		for (const auto& n : nodes) {
			CHECK(n.source == nullptr);
			CHECK(n.index == (ui32)-1);
			if (n.name != nullptr) {
				bool ownedByStorage = false;
				for (const auto& s : names) {
					if (n.name == s.c_str()) { ownedByStorage = true; break; }
				}
				CHECK(ownedByStorage);
			}
		}

		CStringArena targetArena;
		CFolder* root = engine.DetachResult(targetArena);
		CHECK(root != NULL);
		delete root;
	}
	// Engine, its arenas, and the detached tree are gone; the snapshot must
	// still be fully usable.

	bool foundBigFile = false;
	bool foundSubFolder = false;
	for (const auto& n : nodes) {
		if (n.name != nullptr) {
			CHECK(wcslen(n.name) > 0);
			if (wcscmp(n.name, L"bigfile.dat") == 0) foundBigFile = true;
			if (wcscmp(n.name, L"SubFolder") == 0) foundSubFolder = true;
		}
	}
	CHECK(foundBigFile);
	CHECK(foundSubFolder);

	DeleteTestDirectory(tempDir);
	return 1;
}

static int test_missing_scan_root_is_not_success()
{
	std::wstring tempDir = CreateTempTestDirectory();
	AsyncScanEngine engine;
	CHECK(engine.StartScan(tempDir + L"\\missing\\", 0, false, 2));
	engine.WaitForCompletion();
	CHECK(!engine.GetProgress().isComplete);
	CHECK(engine.GetProgress().isFailed);
	CHECK(!engine.GetProgress().isCancelled);
	CHECK(engine.GetProgress().skippedDirectories == 1);
	CHECK(engine.GetProgress().firstError != ERROR_SUCCESS);
	CStringArena arena;
	CFolder* root = engine.DetachResult(arena);
	CHECK(root == nullptr);
	CHECK(engine.StartScan(tempDir, 0, false, 2));
	engine.WaitForCompletion();
	CHECK(engine.GetProgress().isComplete);
	CHECK(!engine.GetProgress().isFailed);
	CHECK(engine.GetProgress().skippedDirectories == 0);
	CHECK(engine.GetProgress().firstError == ERROR_SUCCESS);
	DeleteTestDirectory(tempDir);
	return 1;
}

static int test_live_layout_allocation_failures()
{
	std::wstring tempDir = CreateTempTestDirectory();
	CreateDirectoryW((tempDir + L"\\child").c_str(), nullptr);
	CreateDummyFile(tempDir + L"\\child\\file.txt", 100);
	AsyncScanEngine engine;
	CHECK(engine.StartScan(tempDir, 0, false, 2));
	engine.WaitForCompletion();
	int failures = 0;
	bool completedSweep = false;
	for (int failAt = 0; failAt < 100; ++failAt) {
		std::vector<TreemapNode> nodes;
		std::vector<std::wstring> names;
		allocationFailed = false;
		allocationsBeforeFailure = failAt;
		bool escaped = false;
		try { engine.GenerateLiveLayout(1024, 768, 1000, 100, TreemapConfig{}, nodes, names); }
		catch (const std::bad_alloc&) { escaped = true; }
		allocationsBeforeFailure = -1;
		CHECK(!escaped);
		if (!allocationFailed) { CHECK(!nodes.empty()); completedSweep = true; break; }
		++failures;
		CHECK(nodes.empty());
		CHECK(names.empty());
		// The borrowed snapshot must never delete the real subtree.
		engine.GenerateLiveLayout(1024, 768, 1000, 100, TreemapConfig{}, nodes, names);
		CHECK(!nodes.empty());
	}
	CHECK(failures >= 5);
	CHECK(completedSweep);
	CStringArena arena;
	CFolder* root = engine.DetachResult(arena);
	CHECK(root != nullptr && root->SizeTotal() == 100);
	delete root;
	DeleteTestDirectory(tempDir);
	return 1;
}

static int test_empty_scan_root_is_success()
{
	std::wstring tempDir = CreateTempTestDirectory();
	AsyncScanEngine engine;
	CHECK(engine.StartScan(tempDir, 0, false, 2));
	engine.WaitForCompletion();
	CHECK(engine.GetProgress().isComplete);
	CHECK(!engine.GetProgress().isPartial);
	CHECK(!engine.GetProgress().isFailed);
	DeleteTestDirectory(tempDir);
	return 1;
}

static int test_depth_limit_reports_partial_scan()
{
	std::wstring tempDir = PathUtil::PrepareLongPath(CreateTempTestDirectory());
	std::wstring path = tempDir;
	for (int i = 0; i < 130; ++i) {
		path += L"\\d";
		CHECK(CreateDirectoryW(path.c_str(), nullptr));
	}
	CreateDummyFile(path + L"\\deep.txt", 100);
	AsyncScanEngine engine;
	CHECK(engine.StartScan(tempDir, 0, false, 2));
	engine.WaitForCompletion();
	auto p = engine.GetProgress();
	CHECK(p.isPartial && !p.isComplete && !p.isFailed);
	CHECK(p.skippedDirectories == 1 && p.firstError == ERROR_DIRECTORY);
	CStringArena arena;
	CFolder* root = engine.DetachResult(arena);
	CHECK(root != nullptr);
	delete root;
	DeleteTestDirectory(tempDir);
	return 1;
}

static int test_access_denied_reports_scan_status()
{
	std::wstring tempDir = CreateTempTestDirectory();
	std::wstring blocked = tempDir + L"\\blocked";
	CHECK(CreateDirectoryW(blocked.c_str(), nullptr));
	CreateDummyFile(tempDir + L"\\visible.txt", 100);
	ACL emptyAcl;
	CHECK(InitializeAcl(&emptyAcl, sizeof(emptyAcl), ACL_REVISION));
	CHECK(SetNamedSecurityInfoW(&blocked[0], SE_FILE_OBJECT,
		DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION,
		nullptr, nullptr, &emptyAcl, nullptr) == ERROR_SUCCESS);
	// Restore access before assertions/cleanup, including unexpected exceptions.
	struct RestoreAccess {
		std::wstring& path;
		~RestoreAccess() { SetNamedSecurityInfoW(&path[0], SE_FILE_OBJECT,
			DACL_SECURITY_INFORMATION | UNPROTECTED_DACL_SECURITY_INFORMATION,
			nullptr, nullptr, nullptr, nullptr); }
	};
	ScanProgress partial{}, failed{};
	std::vector<std::wstring> skippedPaths;
	{
		RestoreAccess restore{blocked};
		AsyncScanEngine engine;
		engine.StartScan(tempDir, 0, false, 2);
		engine.WaitForCompletion();
		partial = engine.GetProgress();
		skippedPaths = engine.GetSkippedDirectories();
		engine.StartScan(blocked, 0, false, 2);
		engine.WaitForCompletion();
		failed = engine.GetProgress();
	}
	DeleteTestDirectory(tempDir);
	CHECK(partial.isPartial && !partial.isComplete && !partial.isFailed);
	CHECK(partial.skippedDirectories == 1 && partial.firstError == ERROR_ACCESS_DENIED);
	CHECK(skippedPaths.size() == 1 && (skippedPaths[0] == blocked
		|| skippedPaths[0] == blocked + L"\\"));
	CHECK(failed.isFailed && !failed.isComplete && !failed.isCancelled);
	CHECK(failed.firstError == ERROR_ACCESS_DENIED);
	return 1;
}

static int test_batched_scan_and_incremental_live_sizes()
{
	// Create >256 files in a nested directory to cross the kFileBatchSize (256)
	// boundary and verify incremental parent size propagation matches finalized totals.
	std::wstring tempDir = CreateTempTestDirectory();
	std::wstring sub = tempDir + L"\\batch_sub";
	std::wstring deep = sub + L"\\deep";
	CHECK(CreateDirectoryW(sub.c_str(), nullptr));
	CHECK(CreateDirectoryW(deep.c_str(), nullptr));

	for (int i = 0; i < 300; ++i) {
		CreateDummyFile(deep + L"\\f_" + std::to_wstring(i) + L".bin", 10);
	}
	CreateDummyFile(sub + L"\\sibling.bin", 2000);

	AsyncScanEngine engine;
	CHECK(engine.StartScan(PathUtil::EnsureTrailingBackslash(PathUtil::PrepareLongPath(tempDir)), 0, false, 2));
	while (engine.IsScanning()) {
		Sleep(5);
	}
	engine.WaitForCompletion();

	ScanProgress p = engine.GetProgress();
	CHECK(p.isComplete && !p.isFailed && !p.isCancelled);
	CHECK(p.numFiles == 301);
	CHECK(p.numFolders == 2);
	CHECK(p.bytesScanned == 5000);

	std::vector<TreemapNode> nodes;
	std::vector<std::wstring> names;
	engine.GenerateLiveLayout(1000, 500, 0, 0, TreemapConfig{}, nodes, names);
	bool foundBatchSub = false, foundDeep = false;
	for (const auto& n : nodes) {
		if (n.name != nullptr && wcscmp(n.name, L"batch_sub") == 0) {
			foundBatchSub = true;
			CHECK(n.w == 1000 && n.h == 500);
		}
		if (n.name != nullptr && wcscmp(n.name, L"deep") == 0) {
			foundDeep = true;
			CHECK(n.w > 0 && n.h > 0);
		}
	}
	CHECK(foundBatchSub && foundDeep);

	CStringArena arena;
	CFolder* root = engine.DetachResult(arena);
	CHECK(root != nullptr && root->SizeTotal() == 5000);
	delete root;
	DeleteTestDirectory(tempDir);
	return 1;
}

static int test_scan_allocation_errors(const char* stage)
{
	const auto path = CreateTempTestDirectory();
	CreateDummyFile(path + L"\\alpha", 1);
	CreateDummyFile(path + L"\\beta", 2);
	CHECK(CreateDirectoryW((path + L"\\child").c_str(), nullptr));
#ifdef _DEBUG
	_CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
	_CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
	_CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
	_CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
	_set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#endif
	const bool startup = !strcmp(stage, "startup");
	const bool worker = !strcmp(stage, "worker");
	int failures = 0;
	for (int failAt = 0; failAt < (startup ? 64 : 1); ++failAt) {
		AsyncScanEngine engine;
		bool escaped = false;
		bool started = false;
		allocationFailed = false;
		fprintf(stderr, "Testing %s allocation %d\n", stage, failAt);
		failWorkerFolder.store(worker);
		try {
			if (startup) allocationsBeforeFailure = failAt;
			started = engine.StartScan(path, 0, false, 2);
			allocationsBeforeFailure = -1;
			if (started) {
				while (engine.IsScanning()) Sleep(1);
				if (!startup && !worker) allocationsBeforeFailure = 0;
				engine.WaitForCompletion();
			}
		} catch (const std::bad_alloc&) {
			escaped = true;
		}
		allocationsBeforeFailure = -1;
		CHECK(!escaped);
		CHECK(engine.IsFinished());
		if (startup && !allocationFailed) {
			CHECK(started && engine.GetProgress().isComplete);
			break;
		}
		++failures;
		CHECK(worker ? !failWorkerFolder.load() : allocationFailed);
		CHECK(started != startup);
		CHECK(engine.GetProgress().isFailed);
		CHECK(engine.GetProgress().firstError == ERROR_NOT_ENOUGH_MEMORY);
		CStringArena arena;
		CHECK(!engine.DetachResult(arena));
		CHECK(engine.StartScan(path, 0, false, 2));
		engine.WaitForCompletion();
		CHECK(engine.GetProgress().isComplete && engine.GetProgress().numFiles == 2);
	}
	DeleteTestDirectory(path);
	CHECK(!startup || (failures >= 5 && failures < 64));
	return 1;
}

int main(int argc, char** argv)
{
	if (argc == 2) return test_scan_allocation_errors(argv[1]) ? 0 : 1;
	if (!AsyncScanTestAccess::test_pending_root_at_stop()) return 1;
	if (!AsyncScanTestAccess::test_error_precedence()) return 1;
	for (const auto when : {AsyncScanTestAccess::StopWhen::ReadPending,
		AsyncScanTestAccess::StopWhen::BeforeRead, AsyncScanTestAccess::StopWhen::FatalError})
		if (!AsyncScanTestAccess::test_blocked_root(when)) return 1;
	if (!test_volume_scan_and_early_stop()) return 1;
	if (!test_missing_scan_root_is_not_success()) return 1;
	if (!test_empty_scan_root_is_success()) return 1;
	if (!test_live_layout_allocation_failures()) return 1;
	if (!test_depth_limit_reports_partial_scan()) return 1;
	if (!test_access_denied_reports_scan_status()) return 1;
	if (!test_async_scan_directory_tree()) return 1;
	if (!test_async_scan_preserves_unicode_names()) return 1;
	if (!test_async_scan_cancellation()) return 1;
	if (!test_async_scan_rescan_after_cancel()) return 1;
	if (!test_async_scan_repeated_shutdown_stress()) return 1;
	if (!test_async_scan_is_scanning_loop_termination()) return 1;
	if (!test_concurrent_live_layout()) return 1;
	if (!test_live_layout_nested_folders()) return 1;
	if (!test_live_layout_during_active_multilevel_scan()) return 1;
	if (!test_live_layout_survives_engine_destruction()) return 1;
	if (!test_batched_scan_and_incremental_live_sizes()) return 1;
	printf("AsyncScan_test passed successfully.\n");
	return 0;
}
