#include "../DiskUsage.h"

#include <stdio.h>
#include <windows.h>
#include <winioctl.h>
#include <atomic>
#include <thread>
#include <vector>

#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			fprintf(stderr, "CHECK failed: %s at %s:%d\n", #condition, __FILE__, __LINE__); \
			return 0; \
		} \
	} while (0)

static int local_files_round_up_to_cluster_size()
{
	SM_FILE_SIZE_INFO info;
	info.logical_size = 4097;
	info.allocated_size = 0;
	info.attributes = FILE_ATTRIBUTE_ARCHIVE;
	info.has_allocated_size = 0;

	CHECK(SM_ChooseDisplayedFileSize(&info, 4095, 1) == 8192);
	CHECK(SM_ChooseDisplayedFileSize(&info, 4095, 0) == 8192);
	return 1;
}

static int local_files_keep_zero_and_exact_cluster_sizes()
{
	SM_FILE_SIZE_INFO info;
	info.logical_size = 0;
	info.allocated_size = 0;
	info.attributes = FILE_ATTRIBUTE_ARCHIVE;
	info.has_allocated_size = 0;

	CHECK(SM_ChooseDisplayedFileSize(&info, 4095, 1) == 0);
	CHECK(SM_ChooseDisplayedFileSize(&info, 4095, 0) == 0);

	info.logical_size = 4096;
	CHECK(SM_ChooseDisplayedFileSize(&info, 4095, 1) == 4096);
	CHECK(SM_ChooseDisplayedFileSize(&info, 4095, 0) == 4096);
	return 1;
}

static int ordinary_files_do_not_need_allocated_size_lookup()
{
	CHECK(!SM_ShouldLoadAllocatedSize(FILE_ATTRIBUTE_ARCHIVE));
	return 1;
}

static int sparse_files_need_allocated_size_lookup()
{
	CHECK(SM_ShouldLoadAllocatedSize(FILE_ATTRIBUTE_SPARSE_FILE));
	return 1;
}

static int cloud_placeholders_need_local_metadata()
{
	CHECK(SM_ShouldLoadAllocatedSize(FILE_ATTRIBUTE_OFFLINE));
	CHECK(SM_ShouldLoadAllocatedSize(FILE_ATTRIBUTE_UNPINNED));
	CHECK(!SM_ShouldLoadAllocatedSize(FILE_ATTRIBUTE_RECALL_ON_OPEN));
	CHECK(!SM_ShouldLoadAllocatedSize(FILE_ATTRIBUTE_RECALL_ON_OPEN | FILE_ATTRIBUTE_REPARSE_POINT |
		FILE_ATTRIBUTE_SPARSE_FILE | FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_UNPINNED));
	CHECK(SM_ShouldLoadAllocatedSize(FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS));
	return 1;
}

static int sparse_files_use_allocated_size()
{
	SM_FILE_SIZE_INFO info;
	info.logical_size = 119ULL * 1024ULL * 1024ULL * 1024ULL;
	info.allocated_size = 57344;
	info.attributes = FILE_ATTRIBUTE_SPARSE_FILE;
	info.has_allocated_size = 1;

	CHECK(SM_ChooseDisplayedFileSize(&info, 4095, 1) == 57344);
	return 1;
}

static int cloud_files_count_only_known_local_bytes()
{
	SM_FILE_SIZE_INFO info;
	info.logical_size = 50ULL * 1024ULL * 1024ULL * 1024ULL;
	info.allocated_size = 4096;
	info.attributes = FILE_ATTRIBUTE_UNPINNED;
	info.has_allocated_size = 1;

	CHECK(SM_ChooseDisplayedFileSize(&info, 4095, 0) == 4096);
	info.attributes |= FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS | FILE_ATTRIBUTE_REPARSE_POINT;
	CHECK(SM_ChooseDisplayedFileSize(&info, 4095, 1) == 4096);
	info.has_allocated_size = 0;
	CHECK(SM_ChooseDisplayedFileSize(&info, 4095, 1) == 0);
	return 1;
}

static int logical_size_is_preserved_for_details()
{
	SM_FILE_SIZE_INFO info;
	info.logical_size = 123456789;
	info.allocated_size = 4096;
	info.attributes = FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_OFFLINE;
	info.has_allocated_size = 1;

	CHECK(SM_GetLogicalFileSize(&info) == 123456789);
	return 1;
}

// Exercise the real metadata query with local bytes and holes. Only the
// directory attributes passed to the scanner simulate a cloud provider.
static int local_allocation_with_cloud_attributes(bool compressed)
{
	wchar_t temp[MAX_PATH]{}, path[MAX_PATH]{};
	DWORD length = GetTempPathW(MAX_PATH, temp);
	CHECK(length && length < MAX_PATH);
	if (temp[1] != L':') return 1;
	wchar_t drive[] = { temp[0], L':', L'\\', 0 };
	if (GetDriveTypeW(drive) != DRIVE_FIXED) return 1;
	DWORD flags = 0;
	CHECK(GetVolumeInformationW(drive, nullptr, 0, nullptr, nullptr, &flags, nullptr, 0));
	if (!(flags & (compressed ? FILE_FILE_COMPRESSION : FILE_SUPPORTS_SPARSE_FILES))) return 1;

	CHECK(GetTempFileNameW(temp, L"SMD", 0, path));
	HANDLE file = CreateFileW(path, GENERIC_READ | GENERIC_WRITE,
		FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
		OPEN_EXISTING, FILE_FLAG_DELETE_ON_CLOSE, nullptr);
	if (file == INVALID_HANDLE_VALUE) DeleteFileW(path);
	CHECK(file != INVALID_HANDLE_VALUE);
	struct Close { HANDLE handle; ~Close() { CloseHandle(handle); } } close{file};
	DWORD count = 0;
	USHORT format = COMPRESSION_FORMAT_DEFAULT;
	if (compressed) {
		CHECK(DeviceIoControl(file, FSCTL_SET_COMPRESSION, &format, sizeof(format),
			nullptr, 0, &count, nullptr));
	} else {
		CHECK(DeviceIoControl(file, FSCTL_SET_SPARSE, nullptr, 0, nullptr, 0, &count, nullptr));
	}
	std::vector<BYTE> data(compressed ? 1024 * 1024 : 4096, 0x41);
	if (!compressed) {
		LARGE_INTEGER offset{};
		offset.QuadPart = 16 * 1024 * 1024;
		CHECK(SetFilePointerEx(file, offset, nullptr, FILE_BEGIN));
	}
	CHECK(WriteFile(file, data.data(), (DWORD)data.size(), &count, nullptr) && count == data.size());
	CHECK(FlushFileBuffers(file));
	LARGE_INTEGER logical{};
	CHECK(GetFileSizeEx(file, &logical));
	DWORD high = 0;
	const DWORD low = GetCompressedFileSizeW(path, &high);
	CHECK(low != INVALID_FILE_SIZE && !high && low > 0 && low < logical.QuadPart);
	WIN32_FIND_DATAW entry{};
	entry.nFileSizeLow = logical.LowPart;
	entry.dwFileAttributes = compressed ? FILE_ATTRIBUTE_COMPRESSED : FILE_ATTRIBUTE_SPARSE_FILE;
	const DWORD local = entry.dwFileAttributes;
	const DWORD markers[] = {
		0, FILE_ATTRIBUTE_OFFLINE, FILE_ATTRIBUTE_UNPINNED,
		FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS, FILE_ATTRIBUTE_RECALL_ON_OPEN,
		FILE_ATTRIBUTE_RECALL_ON_OPEN | FILE_ATTRIBUTE_UNPINNED | FILE_ATTRIBUTE_SPARSE_FILE
	};
	for (DWORD marker : markers) {
		entry.dwFileAttributes = local | marker | (marker ? FILE_ATTRIBUTE_REPARSE_POINT : 0);
		SM_FILE_SIZE_INFO info{};
		CHECK(SM_LoadFileSizeInfoW(path, &entry, &info));
		CHECK(info.logical_size == logical.LowPart);
		const bool virtualOnly = (marker & FILE_ATTRIBUTE_RECALL_ON_OPEN) != 0;
		CHECK(info.has_allocated_size == !virtualOnly);
		CHECK(SM_ChooseDisplayedFileSize(&info, 4095, 1) == (virtualOnly ? 0 : low));
	}
	return 1;
}

static int concurrent_allocated_size_lookup()
{
	wchar_t temp[MAX_PATH], file[MAX_PATH];
	CHECK(GetTempPathW(MAX_PATH, temp) != 0);
	CHECK(GetTempFileNameW(temp, L"SMD", 0, file) != 0);
	std::atomic<int> ready{0}, failures{0};
	std::atomic<bool> start{false};
	std::vector<std::thread> workers;
	for (int i = 0; i < 16; ++i) {
		workers.emplace_back([&]() {
			++ready;
			while (!start.load()) std::this_thread::yield();
			// The flag forces lookup; the real empty file has zero allocated bytes.
			WIN32_FIND_DATAW wideData{};
			wideData.dwFileAttributes = FILE_ATTRIBUTE_SPARSE_FILE;
			for (int j = 0; j < 100; ++j) {
				SM_FILE_SIZE_INFO w{};
				if (!SM_LoadFileSizeInfoW(file, &wideData, &w) || !w.has_allocated_size || w.allocated_size != 0) ++failures;
			}
		});
	}
	while (ready.load() != 16) std::this_thread::yield();
	start.store(true);
	for (auto& worker : workers) worker.join();
	WIN32_FIND_DATAW cloud{};
	cloud.dwFileAttributes = FILE_ATTRIBUTE_UNPINNED;
	cloud.nFileSizeLow = 4096;
	SM_FILE_SIZE_INFO metadata{};
	int queried = SM_LoadFileSizeInfoW(file, &cloud, &metadata);
	DeleteFileW(file);
	CHECK(queried && metadata.has_allocated_size && metadata.allocated_size == 0);
	CHECK(SM_LoadFileSizeInfoW(file, &cloud, &metadata) && !metadata.has_allocated_size);
	CHECK(SM_ChooseDisplayedFileSize(&metadata, 4095, 1) == 0);
	CHECK(failures.load() == 0);
	return 1;
}

int main()
{
	if (!local_allocation_with_cloud_attributes(false)) return 1;
	if (!local_allocation_with_cloud_attributes(true)) return 1;
	if (!concurrent_allocated_size_lookup()) return 1;
	if (!local_files_round_up_to_cluster_size()) return 1;
	if (!local_files_keep_zero_and_exact_cluster_sizes()) return 1;
	if (!ordinary_files_do_not_need_allocated_size_lookup()) return 1;
	if (!sparse_files_need_allocated_size_lookup()) return 1;
	if (!cloud_placeholders_need_local_metadata()) return 1;
	if (!sparse_files_use_allocated_size()) return 1;
	if (!cloud_files_count_only_known_local_bytes()) return 1;
	if (!logical_size_is_preserved_for_details()) return 1;
	return 0;
}
