#include "../DpiUtil.h"
#include <stdio.h>

#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			fprintf(stderr, "CHECK failed: %s at %s:%d\n", #condition, __FILE__, __LINE__); \
			fflush(stderr); \
			return 0; \
		} \
	} while (0)

static int test_scale_for_dpi()
{
	CHECK(SM_ScaleForDpi(10, 0) == 10);
	CHECK(SM_ScaleForDpi(10, 96) == 10);
	CHECK(SM_ScaleForDpi(10, 120) == 13);
	CHECK(SM_ScaleForDpi(10, 144) == 15);
	CHECK(SM_ScaleForDpi(10, 168) == 18);
	CHECK(SM_ScaleForDpi(10, 192) == 20);
	CHECK(SM_ScaleForDpi(10, 240) == 25);
	CHECK(SM_ScaleForDpi(10, 288) == 30);

	CHECK(SM_ScaleMin1(0, 96) == 1);
	CHECK(SM_ScaleMin1(1, 96) == 1);
	CHECK(SM_ScaleMin1(1, 144) == 2);
	CHECK(SM_ScaleMin1(1, 192) == 2);
	CHECK(SM_ScaleMin1(1, 288) == 3);
	return 1;
}

static int test_clamp_rect_to_work_area()
{
	RECT work4k = { 0, 0, 3840, 2100 };

	// Normal rect stays untouched
	RECT r1 = { 100, 100, 1200, 900 };
	RECT c1 = SM_ClampRectToWorkArea(r1, work4k, 8);
	CHECK(c1.left == 100 && c1.top == 100 && c1.right == 1200 && c1.bottom == 900);

	// Inverted coordinates normalize and clamp oversized dimensions
	RECT r2 = { 5000, 3000, 0, 0 };
	RECT c2 = SM_ClampRectToWorkArea(r2, work4k, 8);
	CHECK(c2.left < c2.right && c2.top < c2.bottom);
	CHECK(c2.right - c2.left <= 3840 && c2.bottom - c2.top <= 2100);
	CHECK(c2.left <= 3840 - 8 && c2.top <= 2100 - 8);

	// Secondary monitor with negative coordinates (left of primary)
	RECT workLeft = { -1920, 0, 0, 1040 };
	RECT r3 = { -1800, 50, -200, 950 };
	RECT c3 = SM_ClampRectToWorkArea(r3, workLeft, 8);
	CHECK(c3.left == -1800 && c3.top == 50 && c3.right == -200 && c3.bottom == 950);

	// Off-screen to the far left is nudged back with minVisiblePx inside workLeft
	RECT r4 = { -2500, 100, -2100, 500 };
	RECT c4 = SM_ClampRectToWorkArea(r4, workLeft, 8);
	CHECK(c4.right >= workLeft.left + 8);
	CHECK(c4.right - c4.left == 400);

	return 1;
}

static int test_ui_font_creation()
{
	HFONT f96 = SM_CreateUiFontForDpi(96);
	CHECK(f96 != NULL);
	::DeleteObject(f96);

	HFONT f192 = SM_CreateUiFontForDpi(192, 9, FW_NORMAL, L"Tahoma");
	CHECK(f192 != NULL);
	LOGFONTW lf;
	CHECK(::GetObjectW(f192, sizeof(lf), &lf) == sizeof(lf));
	CHECK(lf.lfHeight == -::MulDiv(9, 192, 72));
	::DeleteObject(f192);

	return 1;
}

static int test_effective_dpi_and_scale_normalization()
{
	CHECK(SM_NormalizeUiScale(0) == 0);
	CHECK(SM_NormalizeUiScale(100) == 100);
	CHECK(SM_NormalizeUiScale(110) == 110);
	CHECK(SM_NormalizeUiScale(125) == 125);
	CHECK(SM_NormalizeUiScale(150) == 150);
	CHECK(SM_NormalizeUiScale(175) == 175);
	CHECK(SM_NormalizeUiScale(99) == 0);
	CHECK(SM_NormalizeUiScale(-10) == 0);

	// Default (0 / 100): exact native monitor DPI with no extra zoom
	CHECK(SM_ComputeEffectiveDpi(0, 0) == 96);
	CHECK(SM_ComputeEffectiveDpi(96, 0) == 96);
	CHECK(SM_ComputeEffectiveDpi(144, 0) == 144);
	CHECK(SM_ComputeEffectiveDpi(192, 0) == 192);
	CHECK(SM_ComputeEffectiveDpi(144, 100) == 144);

	// Explicit scale multipliers
	CHECK(SM_ComputeEffectiveDpi(144, 110) == 158);
	CHECK(SM_ComputeEffectiveDpi(144, 125) == 180);
	CHECK(SM_ComputeEffectiveDpi(96, 150) == 144);
	CHECK(SM_ComputeEffectiveDpi(192, 175) == 336);

	// Clamping bounds
	CHECK(SM_ComputeEffectiveDpi(288, 175) == 384);

	return 1;
}

int main()
{
	if (!test_scale_for_dpi()) return 1;
	if (!test_clamp_rect_to_work_area()) return 1;
	if (!test_ui_font_creation()) return 1;
	if (!test_effective_dpi_and_scale_normalization()) return 1;
	printf("DpiUtil_test passed successfully.\n");
	return 0;
}
