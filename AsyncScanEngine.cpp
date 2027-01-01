#include "AsyncScanEngine.h"
#include "Folder.h"
#include "DiskUsage.h"
#include "PathUtil.h"
#include "ScanAccounting.h"

#include <windows.h>
#include <algorithm>
#ifdef ASYNC_SCAN_BENCHMARK
#include <chrono>
#endif

#ifdef ASYNC_SCAN_BENCHMARK
namespace {
static ui64 BenchmarkNowNanoseconds()
{
	return (ui64)std::chrono::duration_cast<std::chrono::nanoseconds>(
		std::chrono::steady_clock::now().time_since_epoch()).count();
}

static size_t HistogramBucket(ui64 nanoseconds)
{
	size_t bucket = 0;
	while (bucket < 63 && nanoseconds > ((ui64)1 << bucket)) ++bucket;
	return bucket;
}

static void UpdateMaximum(ui64& target, ui64 value)
{
	if (target < value) target = value;
}

static ui64 HistogramPercentile(const std::array<ui64, 64>& histogram,
	ui64 count, unsigned int percentile)
{
	if (count == 0) return 0;
	ui64 wanted = (count * percentile + 99) / 100;
	ui64 accumulated = 0;
	for (size_t i = 0; i < histogram.size(); ++i) {
		accumulated += histogram[i];
		if (accumulated >= wanted) return (ui64)1 << i;
	}
	return (ui64)1 << 63;
}

}

AsyncScanEngine::MeasuredTreeLock::MeasuredTreeLock(AsyncScanEngine& engine, LockMetricKind kind, size_t workerIndex)
	: m_lock(engine.m_treeMutex, std::defer_lock),
	  m_metrics(kind == LockMetricKind::WorkerMutation
		? &engine.m_workerMutationMetrics[workerIndex] : &engine.m_layoutMetrics)
{
	m_measure = kind == LockMetricKind::Layout;
	if (kind == LockMetricKind::WorkerMutation) {
		++engine.m_workerMutationTotalCounts[workerIndex];
		// One deterministic sample per 256 mutations on each worker. Each worker
		// owns its sequence and metric slot, so this adds no cross-worker traffic.
		m_measure = (engine.m_workerMutationSequences[workerIndex]++ & 255) == 0;
	}
	if (!m_measure) {
		m_lock.lock();
		return;
	}
	ui64 before = BenchmarkNowNanoseconds();
	m_lock.lock();
	ui64 acquired = BenchmarkNowNanoseconds();
	m_waitNanoseconds = acquired - before;
	m_acquiredAt = acquired;
}

AsyncScanEngine::MeasuredTreeLock::~MeasuredTreeLock()
{
	if (!m_measure) {
		m_lock.unlock();
		return;
	}
	ui64 hold = BenchmarkNowNanoseconds() - m_acquiredAt;
	m_lock.unlock();
	++m_metrics->count;
	m_metrics->waitNanoseconds += m_waitNanoseconds;
	UpdateMaximum(m_metrics->maxWaitNanoseconds, m_waitNanoseconds);
	++m_metrics->waitHistogram[HistogramBucket(m_waitNanoseconds)];
	m_metrics->holdNanoseconds += hold;
	UpdateMaximum(m_metrics->maxHoldNanoseconds, hold);
	++m_metrics->holdHistogram[HistogramBucket(hold)];
}

TreeLockMetricSnapshot AsyncScanEngine::ReadMetrics(const BenchmarkLockMetrics& metrics)
{
	TreeLockMetricSnapshot result;
	result.count = metrics.count;
	result.waitNanoseconds = metrics.waitNanoseconds;
	result.maxWaitNanoseconds = metrics.maxWaitNanoseconds;
	result.holdNanoseconds = metrics.holdNanoseconds;
	result.maxHoldNanoseconds = metrics.maxHoldNanoseconds;
	result.p95WaitNanoseconds = HistogramPercentile(metrics.waitHistogram, result.count, 95);
	result.p95HoldNanoseconds = HistogramPercentile(metrics.holdHistogram, result.count, 95);
	return result;
}

ui64 AsyncScanEngine::GetWorkerMutationAcquisitionCount() const
{
	ui64 total = 0;
	for (ui64 count : m_workerMutationTotalCounts) total += count;
	return total;
}

TreeLockMetricSnapshot AsyncScanEngine::GetWorkerMutationLockMetrics() const
{
	BenchmarkLockMetrics aggregate;
	for (const auto& worker : m_workerMutationMetrics) {
		aggregate.count += worker.count;
		aggregate.waitNanoseconds += worker.waitNanoseconds;
		aggregate.maxWaitNanoseconds = (std::max)(aggregate.maxWaitNanoseconds, worker.maxWaitNanoseconds);
		aggregate.holdNanoseconds += worker.holdNanoseconds;
		aggregate.maxHoldNanoseconds = (std::max)(aggregate.maxHoldNanoseconds, worker.maxHoldNanoseconds);
		for (size_t i = 0; i < aggregate.waitHistogram.size(); ++i) {
			aggregate.waitHistogram[i] += worker.waitHistogram[i];
			aggregate.holdHistogram[i] += worker.holdHistogram[i];
		}
	}
	return ReadMetrics(aggregate);
}

TreeLockMetricSnapshot AsyncScanEngine::GetLayoutLockMetrics() const
{
	return ReadMetrics(m_layoutMetrics);
}
#endif

AsyncScanEngine::AsyncScanEngine()
	: m_clusterMask(0)
	, m_aligned(false)
	, m_numThreads(1)
{
}

AsyncScanEngine::~AsyncScanEngine()
{
	Cancel();
	WaitForCompletion();
	if (m_rootFolder != nullptr) {
		delete m_rootFolder;
		m_rootFolder = nullptr;
	}
}

bool AsyncScanEngine::StartScan(const std::wstring& rootPath, ui64 clusterMask, bool aligned, unsigned int threadCount)
{
	return StartScanImpl(rootPath, clusterMask, aligned, threadCount, false);
}

bool AsyncScanEngine::StartVolumeScan(const std::wstring& rootPath, unsigned int threadCount)
{
	return StartScanImpl(rootPath, 0, true, threadCount, true);
}

bool AsyncScanEngine::StartScanImpl(const std::wstring& rootPath, ui64 clusterMask, bool aligned,
	unsigned int threadCount, bool queryVolume) try
{
	if (m_running.load()) return false;

	m_fatalError.store(ERROR_SUCCESS);
	m_complete.store(false);
	m_firstError.store(ERROR_SUCCESS);
	m_queryVolume = queryVolume;
	m_rootPath = rootPath;
	m_clusterMask = clusterMask;
	m_aligned = aligned;

	if (threadCount == 0) {
		unsigned int hw = std::thread::hardware_concurrency();
		m_numThreads = hw > 0 ? (std::min)((std::max)(hw, 2u), 16u) : 4u;
	} else {
		m_numThreads = threadCount;
	}

	m_numFiles.store(0);
	m_numFolders.store(0);
	m_bytesScanned.store(0);
#ifdef ASYNC_SCAN_BENCHMARK
	m_workerMutationMetrics.assign(m_numThreads, BenchmarkLockMetrics{});
	m_workerMutationSequences.assign(m_numThreads, 0);
	m_workerMutationTotalCounts.assign(m_numThreads, 0);
	m_layoutMetrics = BenchmarkLockMetrics{};
#endif
	m_cancelled.store(false);
	m_skippedDirectories.store(0);
	{
		std::lock_guard<std::mutex> lock(m_diagnosticsMutex);
		m_skippedPaths.clear();
	}
	m_stopWorkers.store(false);
	m_pendingTasks.store(0);

	{
		std::lock_guard<std::mutex> lock(m_pathMutex);
		m_volume = {};
		m_latestPath = rootPath;
	}

	if (m_rootFolder != nullptr) {
		delete m_rootFolder;
		m_rootFolder = nullptr;
	}
	m_rootArena.Reset();

	m_rootFolder = new CFolder;

	m_workerArenas.clear();
	for (size_t i = 0; i < m_numThreads; ++i) {
		m_workerArenas.push_back(std::make_unique<CStringArena>());
	}

	m_running.store(true);
	m_workers.reserve(m_numThreads);

	// Start worker threads
	m_workers.clear();
	for (size_t i = 0; i < m_numThreads; ++i) {
		m_workers.emplace_back(&AsyncScanEngine::WorkerThread, this, i);
		// Workers cannot exit before a task or stop request is published.
		m_activeWorkers.fetch_add(1);
	}

	// Enqueue root task
	{
		std::lock_guard<std::mutex> lock(m_queueMutex);
		m_taskQueue.emplace(m_rootFolder, m_rootPath, 0);
		m_pendingTasks.store(1);
	}
	m_queueCv.notify_one();

	return true;
} catch (const std::bad_alloc&) {
	Abort(ERROR_NOT_ENOUGH_MEMORY);
	WaitForCompletion();
	return false;
}
catch (const std::system_error&) {
	Abort(ERROR_NO_SYSTEM_RESOURCES);
	WaitForCompletion();
	return false;
}

void AsyncScanEngine::QueryVolume()
{
	// Only the root task runs at this point. It publishes the size policy to
	// the other workers when it queues child tasks, and metadata to the UI
	// under the progress lock. Never hold a mutex during a volume query.
	const auto path = PathUtil::RemoveLongPathPrefix(m_rootPath);
	ScanVolumeInfo volume;
	DWORD sectors = 0, bytes = 0, freeClusters = 0, clusters = 0;
	if (GetDiskFreeSpaceW(path.c_str(), &sectors, &bytes, &freeClusters, &clusters))
		volume.clusterSize = (ui64)bytes * sectors;
	if (m_cancelled.load()) return;

	ULARGE_INTEGER available{}, total{}, volumeFree{};
	const BOOL gotCapacity = GetDiskFreeSpaceExW(path.c_str(), &available, &total, &volumeFree);
	if (m_cancelled.load()) return;
	if (!gotCapacity) {
		total.QuadPart = volume.clusterSize * clusters;
		available.QuadPart = volumeFree.QuadPart = volume.clusterSize * freeClusters;
	}
	volume.totalSpace = total.QuadPart;
	const auto capacity = ComputeCapacity(volume.totalSpace, available.QuadPart, volumeFree.QuadPart);
	volume.freeSpace = capacity.free;
	volume.usedSpace = capacity.used;
	// Only the extended API lets us compare caller and volume free space.
	volume.wholeVolume = gotCapacity && capacity.wholeVolume;
	wchar_t volumePath[MAX_PATH]{};
	volume.isVolumeRoot = GetVolumePathNameW(path.c_str(), volumePath, _countof(volumePath))
		&& _wcsicmp(path.c_str(), volumePath) == 0;

	m_clusterMask = volume.clusterSize - 1;
	m_aligned = volume.clusterSize != 0 && (volume.clusterSize & m_clusterMask) == 0;
	std::lock_guard<std::mutex> lock(m_pathMutex);
	m_volume = volume;
}

void AsyncScanEngine::WorkerThread(size_t workerIndex)
{
	for (;;) {
		try {
			ScanTask task;
			{
				std::unique_lock<std::mutex> lock(m_queueMutex);
				m_queueCv.wait(lock, [this]() {
					return m_stopWorkers.load() || !m_taskQueue.empty();
				});

				// RequestStop drains queued work. Only cancellation may abandon
				// a task whose pending count has already been published.
				if (m_cancelled.load() || m_taskQueue.empty()) break;

				task = std::move(m_taskQueue.front());
				m_taskQueue.pop();
			}

			if (task.depth == 0 && m_queryVolume && !m_cancelled.load())
				QueryVolume();
			if (!m_cancelled.load())
				ScanSubtree(workerIndex, task.targetFolder, task.path, task.depth);
		} catch (const std::bad_alloc&) {
			Abort(ERROR_NOT_ENOUGH_MEMORY);
			break;
		}

		int remaining = --m_pendingTasks;
		if (remaining == 0) {
			std::lock_guard<std::mutex> lock(m_queueMutex);
			m_doneCv.notify_all();
		}
	}

	m_activeWorkers.fetch_sub(1);
}

static ui64 FileTimeValue(const FILETIME& time)
{
	return ((ui64)time.dwHighDateTime << 32) | time.dwLowDateTime;
}

static void PropagateSizeDeltaLocked(CFolder* folder, ui64 sizeDelta)
{
	if (sizeDelta == 0) return;
	CFolder* cur = folder;
	while (cur != nullptr && cur->parent != nullptr) {
		CFolder* parent = cur->parent;
		unsigned int idx = cur->parentindex;
		parent->sizes[idx] += sizeDelta;
		parent->actualsizes[idx] += sizeDelta;
		parent->size_children += sizeDelta;
		cur = parent;
	}
}

void AsyncScanEngine::ScanSubtree(size_t workerIndex, CFolder* folder, std::wstring& path, unsigned int depth)
{
	if (m_cancelled.load() || folder == nullptr) return;
	if (depth > 128) {
		RecordScanError(ERROR_DIRECTORY, false, path);
		return;
	}

	WIN32_FIND_DATAW finddata;
	std::wstring::size_type baseLength = PathUtil::AppendComponent(path, L"*.*");

	HANDLE handle = depth == 0 && m_rootLookup
		? m_rootLookup(path.c_str(), &finddata)
		: FindFirstFileExW(path.c_str(), FindExInfoBasic, &finddata,
			FindExSearchNameMatch, NULL, FIND_FIRST_EX_LARGE_FETCH);
	DWORD enumerationError = handle == INVALID_HANDLE_VALUE ? GetLastError() : ERROR_SUCCESS;
	// Always close the enumeration handle, including allocation exceptions.
	struct FindHandle {
		HANDLE value;
		~FindHandle() { if (value != INVALID_HANDLE_VALUE) FindClose(value); }
	} findHandle{handle};
	path.resize(baseLength);
	if (handle == INVALID_HANDLE_VALUE) {
		if (m_cancelled.load()) return;
		// FindFirstFileEx reports FILE_NOT_FOUND for an existing empty directory.
		if (enumerationError == ERROR_FILE_NOT_FOUND) {
			DWORD attributes = GetFileAttributesW(path.c_str());
			if (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY)) return;
		}
		RecordScanError(enumerationError, depth == 0, path);
		return;
	}
	BOOL gotfile = (handle != INVALID_HANDLE_VALUE);

	struct PendingFile {
		wchar_t* arenaName;
		ui64 size;
		ui64 actualSize;
		ui64 writeTime;
	};
	struct FoundChildDir {
		std::wstring name;
		ui64 writeTime;
	};

	constexpr size_t kFileBatchSize = 256;
	std::vector<PendingFile> pendingFiles;
	std::vector<FoundChildDir> subdirs;
	CStringArena& workerArena = *m_workerArenas[workerIndex];

	auto flushFileBatch = [&]() -> bool {
		if (pendingFiles.empty()) return true;
		ui64 batchBytes = 0;
		bool ok = true;
		{
#ifdef ASYNC_SCAN_BENCHMARK
			MeasuredTreeLock lock(*this, LockMetricKind::WorkerMutation, workerIndex);
#else
			std::lock_guard<std::mutex> lock(m_treeMutex);
#endif
			for (const auto& f : pendingFiles) {
				if (!folder->AddPreAllocatedFile(f.arenaName, f.size, f.actualSize, f.writeTime)) {
					ok = false;
					break;
				}
				batchBytes += f.size;
			}
			PropagateSizeDeltaLocked(folder, batchBytes);
		}
		if (batchBytes > 0) {
			m_bytesScanned.fetch_add(batchBytes, std::memory_order_relaxed);
		}
		pendingFiles.clear();
		if (!ok) {
			Abort(ERROR_NOT_ENOUGH_MEMORY);
			return false;
		}
		return true;
	};

	while (gotfile && !m_cancelled.load()) {
		if (finddata.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
			if (finddata.cFileName[0] == L'.' && (finddata.cFileName[1] == L'\0'
				|| (finddata.cFileName[1] == L'.' && finddata.cFileName[2] == L'\0'))) {
				goto next_file;
			}
		}

		// Skip name-surrogate reparse points (junctions, symlinks, mount points),
		// for files and directories alike, to prevent circular recursion loops and
		// double counting. Cloud placeholders (OneDrive etc.) are NOT name
		// surrogates and fall through to be scanned normally.
		if (finddata.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) {
			if (IsReparseTagNameSurrogate(finddata.dwReserved0)) {
				goto next_file;
			}
		}

		if (finddata.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
			m_numFolders.fetch_add(1, std::memory_order_relaxed);

			FoundChildDir dir;
			dir.name = finddata.cFileName;
			dir.writeTime = FileTimeValue(finddata.ftLastWriteTime);
			subdirs.push_back(std::move(dir));
		} else {
			m_numFiles.fetch_add(1, std::memory_order_relaxed);

			SM_FILE_SIZE_INFO sizeinfo;
			if (SM_ShouldLoadAllocatedSize(finddata.dwFileAttributes)) {
				std::wstring::size_type fileLength = PathUtil::AppendComponent(path, finddata.cFileName);
				SM_LoadFileSizeInfoW(path.c_str(), &finddata, &sizeinfo);
				path.resize(fileLength);
			} else {
				sizeinfo.logical_size = SM_MakeFileSize(finddata.nFileSizeLow, finddata.nFileSizeHigh);
				sizeinfo.allocated_size = 0;
				sizeinfo.attributes = finddata.dwFileAttributes;
				sizeinfo.has_allocated_size = 0;
			}

			ui64 actualsize = (ui64)SM_GetLogicalFileSize(&sizeinfo);
			ui64 size = (ui64)SM_ChooseDisplayedFileSize(&sizeinfo, m_clusterMask, m_aligned);

			wchar_t* arenaName = SM_ArenaWcsDup(workerArena, finddata.cFileName, (int)wcslen(finddata.cFileName));
			if (arenaName == nullptr) {
				flushFileBatch();
				Abort(ERROR_NOT_ENOUGH_MEMORY);
				break;
			}
			pendingFiles.push_back(PendingFile{arenaName, size, actualsize, FileTimeValue(finddata.ftLastWriteTime)});
			if (pendingFiles.size() >= kFileBatchSize) {
				if (!flushFileBatch()) break;
			}
		}

	next_file:
		gotfile = FindNextFileW(handle, &finddata);
		if (!gotfile && !m_cancelled.load()) {
			DWORD error = GetLastError();
			if (error != ERROR_NO_MORE_FILES) RecordScanError(error, depth == 0, path);
		}
	}

	FindClose(handle);
	findHandle.value = INVALID_HANDLE_VALUE;

	if (!flushFileBatch()) return;
	if (m_cancelled.load()) return;

	// Update reported path for UI
	{
		std::lock_guard<std::mutex> lock(m_pathMutex);
		m_latestPath = path;
	}

	if (subdirs.empty()) return;

	// Prepare child CFolder objects and arena-allocated names outside the global
	// tree lock, then attach the whole directory's children in one lock acquisition.
	struct PreparedSubdir {
		wchar_t* arenaName;
		CFolder* child;
		std::wstring name;
		ui64 writeTime;
	};
	std::vector<PreparedSubdir> prepared;
	prepared.reserve(subdirs.size());
	for (auto& dir : subdirs) {
		if (m_cancelled.load()) break;
		wchar_t* arenaName = SM_ArenaWcsDup(workerArena, dir.name.c_str(), (int)dir.name.length());
		if (arenaName == nullptr) {
			for (auto& p : prepared) delete p.child;
			Abort(ERROR_NOT_ENOUGH_MEMORY);
			return;
		}
		CFolder* child = nullptr;
		try {
			child = new CFolder;
		} catch (...) {
			for (auto& p : prepared) delete p.child;
			throw;
		}
		prepared.push_back(PreparedSubdir{arenaName, child, std::move(dir.name), dir.writeTime});
	}

	if (m_cancelled.load()) {
		for (auto& p : prepared) delete p.child;
		return;
	}

	{
#ifdef ASYNC_SCAN_BENCHMARK
		MeasuredTreeLock lock(*this, LockMetricKind::WorkerMutation, workerIndex);
#else
		std::lock_guard<std::mutex> lock(m_treeMutex);
#endif
		for (size_t i = 0; i < prepared.size(); ++i) {
			if (!folder->AddPreAllocatedFolder(prepared[i].arenaName, prepared[i].child, prepared[i].writeTime)) {
				for (size_t j = i; j < prepared.size(); ++j) delete prepared[j].child;
				Abort(ERROR_NOT_ENOUGH_MEMORY);
				return;
			}
		}
	}

	for (const auto& p : prepared) {
		if (m_cancelled.load()) break;

		std::wstring childPath = path;
		PathUtil::AppendComponent(childPath, p.name.c_str());
		if (!childPath.empty() && childPath.back() != L'\\') {
			childPath += L'\\';
		}

		// Parallelize top directory levels
		bool dispatchedAsTask = false;
		if (depth < 3 && m_numThreads > 1) {
			std::lock_guard<std::mutex> lock(m_queueMutex);
			if (!m_stopWorkers.load() && m_taskQueue.size() < m_numThreads * 2) {
				m_taskQueue.emplace(p.child, childPath, depth + 1);
				m_pendingTasks.fetch_add(1);
				dispatchedAsTask = true;
			}
		}

		if (dispatchedAsTask) {
			m_queueCv.notify_one();
		} else {
			ScanSubtree(workerIndex, p.child, childPath, depth + 1);
		}
	}
}

void AsyncScanEngine::RecordScanError(unsigned long error, bool rootFailure, const std::wstring& path)
{
	// CancelSynchronousIo can interrupt even the first lookup of the root.
	if (m_cancelled.load()) return;
	m_skippedDirectories.fetch_add(1);
	unsigned long expected = ERROR_SUCCESS;
	m_firstError.compare_exchange_strong(expected, error);
	{
		std::lock_guard<std::mutex> lock(m_diagnosticsMutex);
		if (m_skippedPaths.size() < kMaxSkippedPaths) {
			m_skippedPaths.push_back(PathUtil::RemoveLongPathPrefix(path));
		}
	}
	if (rootFailure) Abort(error);
}

void AsyncScanEngine::Abort(unsigned long fatalError)
{
	if (fatalError != ERROR_SUCCESS) {
		unsigned long expected = ERROR_SUCCESS;
		m_fatalError.compare_exchange_strong(expected, fatalError);
	}
	// The stop/cancel flags are set while holding the queue mutex so that a worker
	// checking its wait predicate can never miss the notify that follows (a notify
	// fired between the predicate check and blocking would otherwise be lost).
	{
		std::lock_guard<std::mutex> lock(m_queueMutex);
		m_cancelled.store(true);
		m_stopWorkers.store(true);
	}
	m_queueCv.notify_all();
	m_doneCv.notify_all();
}

void AsyncScanEngine::Cancel()
{
	Abort();

	// Break any worker blocked inside FindFirstFile/FindNextFile on unresponsive
	// media (network shares, spun-down disks) so cancellation stays prompt. Only
	// the owning thread may do this: it touches the thread handles, which
	// WaitForCompletion (same thread) joins and clears.
	for (auto& worker : m_workers) {
		if (worker.joinable()) {
			CancelSynchronousIo(worker.native_handle());
		}
	}
}

void AsyncScanEngine::RequestStop()
{
	{
		std::lock_guard<std::mutex> lock(m_queueMutex);
		m_stopWorkers.store(true);
	}
	m_queueCv.notify_all();
}

void AsyncScanEngine::WaitForCompletion()
{
	if (!m_running.load()) return;

	// Wait until all pending tasks are finished or cancelled
	{
		std::unique_lock<std::mutex> lock(m_queueMutex);
		m_doneCv.wait(lock, [this]() {
			return m_pendingTasks.load() == 0 || m_cancelled.load();
		});

		// Stop workers; set under the mutex so no worker can miss the notify.
		m_stopWorkers.store(true);
	}
	m_queueCv.notify_all();

	for (auto& worker : m_workers) {
		if (worker.joinable()) {
			// A worker can start synchronous I/O just after Cancel checked its
			// handle. Retry while joining, including on fatal worker shutdown,
			// where there may be no UI loop issuing further cancellations.
			if (m_cancelled.load()) {
				while (WaitForSingleObject(worker.native_handle(), 25) == WAIT_TIMEOUT)
					CancelSynchronousIo(worker.native_handle());
			}
			worker.join();
		}
	}
	m_workers.clear();

	// A cancelled scan leaves undispatched tasks behind; their folders are
	// already attached to the tree, so the tasks can simply be dropped.
	{
		std::lock_guard<std::mutex> lock(m_queueMutex);
		while (!m_taskQueue.empty()) m_taskQueue.pop();
		m_pendingTasks.store(0);
	}

	if (!m_cancelled.load() && m_rootFolder != nullptr) {
		// Merge all thread arenas into root arena
		for (auto& arena : m_workerArenas) {
			m_rootArena.Merge(*arena);
		}
		try {
			m_rootFolder->Finalize();
			m_complete.store(true);
		} catch (const std::bad_alloc&) {
			Abort(ERROR_NOT_ENOUGH_MEMORY);
		}
	}

	m_running.store(false);
}

ScanProgress AsyncScanEngine::GetProgress() const
{
	ScanProgress p;
	p.numFiles = m_numFiles.load(std::memory_order_relaxed);
	p.numFolders = m_numFolders.load(std::memory_order_relaxed);
	p.bytesScanned = m_bytesScanned.load(std::memory_order_relaxed);
	p.skippedDirectories = m_skippedDirectories.load();
	const auto fatalError = m_fatalError.load();
	p.isFailed = fatalError != ERROR_SUCCESS;
	p.firstError = p.isFailed ? fatalError : m_firstError.load();
	p.isComplete = m_complete.load() && p.skippedDirectories == 0;
	p.isPartial = m_complete.load() && p.skippedDirectories != 0;
	p.isCancelled = m_cancelled.load() && !p.isFailed;

	{
		std::lock_guard<std::mutex> lock(m_pathMutex);
		p.currentPath = m_latestPath;
		p.volume = m_volume;
	}
	return p;
}

const std::vector<std::wstring>& AsyncScanEngine::GetSkippedDirectories() const
{
	// Callers must read this after WaitForCompletion(), when worker threads
	// can no longer append diagnostics.
	return m_skippedPaths;
}

bool AsyncScanEngine::IsScanning() const
{
	return m_running.load() && !m_complete.load() && !m_cancelled.load() && (m_pendingTasks.load() > 0);
}

bool AsyncScanEngine::IsFinished() const
{
	return m_activeWorkers.load() == 0;
}

bool AsyncScanEngine::IsCancelled() const
{
	return m_cancelled.load() && m_fatalError.load() == ERROR_SUCCESS;
}

CFolder* AsyncScanEngine::DetachResult(CStringArena& targetArena)
{
	std::lock_guard<std::mutex> lock(m_treeMutex);
	if (!m_complete.load() || m_cancelled.load() || m_rootFolder == nullptr) return nullptr;

	targetArena.Merge(m_rootArena);
	CFolder* result = m_rootFolder;
	m_rootFolder = nullptr;
	return result;
}

void AsyncScanEngine::GenerateLiveLayout(
	int w, int h,
	ui64 totalDiskSpace,
	ui64 freeDiskSpace,
	const TreemapConfig& config,
	std::vector<TreemapNode>& outNodes,
	std::vector<std::wstring>& outNameStorage)
{
	outNodes.clear();
	outNameStorage.clear();
	if (w <= 0 || h <= 0) return;

#ifdef ASYNC_SCAN_BENCHMARK
	MeasuredTreeLock lock(*this, LockMetricKind::Layout);
#else
	std::lock_guard<std::mutex> lock(m_treeMutex);
#endif
	if (m_rootFolder == nullptr || m_cancelled.load()) return;

	try {
		// Sizes are maintained incrementally via PropagateSizeDeltaLocked as
		// files are batched in, so no O(N) full-tree ComputeLiveSizes walk is needed.
		unsigned int rootCount = m_rootFolder->cur;
		if (rootCount == 0 && totalDiskSpace == 0) return;

		unsigned int extraItems = 0;
		if (freeDiskSpace > 0 && config.showFreeSpace) extraItems++;

		unsigned int totalItems = rootCount + extraItems;
		if (totalItems == 0) return;

		// The temporary folder borrows both arrays and children. Detach its fields
		// before CFolder's owning destructor runs, on success and exception paths.
		std::vector<wchar_t*> names(totalItems);
		std::vector<CFolder*> children(totalItems);
		std::vector<ui64> sizes(totalItems), actualsizes(totalItems), times(totalItems);
		struct BorrowedFolder : CFolder {
			~BorrowedFolder() {
				names = nullptr; children = nullptr;
				sizes = actualsizes = times = nullptr;
				cur = max = 0;
			}
		} liveRoot;
		liveRoot.names = names.data();
		liveRoot.children = children.data();
		liveRoot.sizes = sizes.data();
		liveRoot.actualsizes = actualsizes.data();
		liveRoot.times = times.data();

		liveRoot.cur = 0;
		liveRoot.max = totalItems;

		for (unsigned int i = 0; i < rootCount; ++i) {
			liveRoot.names[liveRoot.cur] = m_rootFolder->names[i];
			liveRoot.children[liveRoot.cur] = m_rootFolder->children[i];
			liveRoot.sizes[liveRoot.cur] = m_rootFolder->sizes[i];
			liveRoot.actualsizes[liveRoot.cur] = m_rootFolder->actualsizes[i];
			liveRoot.times[liveRoot.cur] = m_rootFolder->times[i];
			liveRoot.cur++;
		}

		if (freeDiskSpace > 0 && config.showFreeSpace) {
			static const wchar_t freeName[] = L"<Free Space>";
			liveRoot.names[liveRoot.cur] = const_cast<wchar_t*>(freeName);
			liveRoot.children[liveRoot.cur] = nullptr;
			liveRoot.sizes[liveRoot.cur] = freeDiskSpace;
			liveRoot.actualsizes[liveRoot.cur] = freeDiskSpace;
			liveRoot.times[liveRoot.cur] = 0;
			liveRoot.cur++;
		}

		TreemapEngine::ComputeLayout(0, 0, w, h, &liveRoot, 0, config, outNodes);

		// Detach the snapshot from the live tree: workers keep mutating folder
		// arrays after this lock is released, and liveRoot dies with this frame.
		// Copying names and nulling source makes the nodes safe to keep and draw.
		// reserve() guarantees no reallocation, so c_str() pointers stay stable.
		outNameStorage.reserve(outNodes.size());
		for (auto& node : outNodes) {
			if (node.name != nullptr) {
				outNameStorage.emplace_back(node.name);
				node.name = outNameStorage.back().c_str();
			}
			node.source = nullptr;
			node.index = (ui32)-1;
		}

	} catch (const std::bad_alloc&) {
		// Discard an incomplete frame; the scan tree remains owned by the engine.
		outNodes.clear();
		outNameStorage.clear();
	}
}
