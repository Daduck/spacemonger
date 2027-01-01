#include "../TipWndText.h"
#include <windows.h>
#include "../TipWnd.h"

#include <stdio.h>
#include <wchar.h>

#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			fprintf(stderr, "CHECK failed: %s at %s:%d\n", #condition, __FILE__, __LINE__); \
			return 0; \
		} \
	} while (0)

static int copies_full_text_and_reports_length()
{
	wchar_t buffer[16];

	CHECK(SM_CopyTipText(buffer, sizeof(buffer) / sizeof(buffer[0]), L"hello") == 5);
	CHECK(wcscmp(buffer, L"hello") == 0);
	return 1;
}

static int truncates_text_to_fit_and_reports_copied_length()
{
	wchar_t buffer[5];

	CHECK(SM_CopyTipText(buffer, sizeof(buffer) / sizeof(buffer[0]), L"hello") == 4);
	CHECK(wcscmp(buffer, L"hell") == 0);
	return 1;
}

static int empty_and_zero_capacity_destinations_are_safe()
{
	wchar_t buffer[1] = {L'x'};

	CHECK(SM_CopyTipText(buffer, _countof(buffer), NULL) == 0);
	CHECK(buffer[0] == L'\0');
	CHECK(SM_CopyTipText(NULL, 0, L"hello") == 0);
	return 1;
}

static int handles_long_show_delays_without_wrapping()
{
	CHECK(SM_TipDelay(-1) == 1);
	CHECK(SM_TipDelay(0) == 1);
	CHECK(SM_TipDelay(250) == 250);
	CHECK(SM_TipDelay(32768) == 32768);
	CHECK(SM_TipDelay(40000) == 40000);
	CHECK(SM_TipDelay(99999) == 99999);
	CHECK(SM_TipDelay(100000) == 99999);
	return 1;
}

static int keeps_tips_in_the_anchor_work_area()
{
	const RECT left{-1920, 340, 0, 1492};
	const POINT edge = SM_TipOrigin({-12, 1470}, {360, 80}, left);
	CHECK(edge.x == -360 && edge.y == 1412);
	const POINT normal = SM_TipOrigin({-1300, 500}, {360, 80}, left);
	CHECK(normal.x == -1300 && normal.y == 500);
	const POINT oversized = SM_TipOrigin({-10, 1490}, {2100, 1400}, left);
	CHECK(oversized.x == left.left && oversized.y == left.top);

	const RECT above{120, -1080, 2040, -48};
	const POINT bottom = SM_TipOrigin({1940, -51}, {300, 160}, above);
	CHECK(bottom.x == 1740 && bottom.y == -208);
	const POINT outside = SM_TipOrigin({100, -1090}, {360, 80}, above);
	CHECK(outside.x == above.left && outside.y == above.top);
	return 1;
}

int main()
{
	if (!copies_full_text_and_reports_length()) return 1;
	if (!truncates_text_to_fit_and_reports_copied_length()) return 1;
	if (!empty_and_zero_capacity_destinations_are_safe()) return 1;
	if (!handles_long_show_delays_without_wrapping()) return 1;
	if (!keeps_tips_in_the_anchor_work_area()) return 1;
	return 0;
}
