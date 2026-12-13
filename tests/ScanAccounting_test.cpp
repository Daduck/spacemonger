#include "ScanAccounting.h"

#include <stdio.h>

#define CHECK(condition) \
	do { \
	if (!(condition)) { \
		fprintf(stderr, "CHECK failed: %s (%s:%d)\n", #condition, __FILE__, __LINE__); \
		return 0; \
	} \
} while (0)

static int test_unaccounted_space_is_clamped()
{
	// A user's 100-byte quota may be smaller than the volume's 600 free bytes.
	auto quota = ComputeCapacity(100, 40, 600);
	CHECK(quota.free == 40 && quota.used == 60 && !quota.wholeVolume);
	auto inconsistent = ComputeCapacity(100, 150, 150);
	CHECK(inconsistent.free == 100 && !inconsistent.used && !inconsistent.wholeVolume);
	auto volume = ComputeCapacity(900, 250, 250);
	CHECK(volume.used == 650 && volume.wholeVolume);
	CHECK(ComputeUnaccountedSpace(900, 650) == 250);
	CHECK(ComputeUnaccountedSpace(900, 900) == 0);
	CHECK(ComputeUnaccountedSpace(900, 950) == 0);
	return 1;
}

int main()
{
	return test_unaccounted_space_is_clamped() ? 0 : 1;
}
