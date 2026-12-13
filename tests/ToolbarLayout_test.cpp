#include "../ToolbarLayout.h"
#include <stdio.h>

#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			fprintf(stderr, "CHECK failed: %s at %s:%d\n", #condition, __FILE__, __LINE__); \
			fflush(stderr); \
			return 0; \
		} \
	} while (0)

static std::vector<SIZE> MeasureLabels(const wchar_t* const labels[10], UINT dpi)
{
	HDC dc = ::GetDC(NULL);
	HFONT font = ::CreateFontW(-SM_ScaleForDpi(9, dpi), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
		DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
		DEFAULT_PITCH | FF_SWISS, L"Tahoma");
	HGDIOBJ old = ::SelectObject(dc, font);

	std::vector<SIZE> sizes(10);
	for (int i = 0; i < 10; ++i) {
		RECT rc = { 0, 0, 0, 0 };
		::DrawTextW(dc, labels[i], -1, &rc, DT_SINGLELINE | DT_CALCRECT | DT_NOPREFIX);
		sizes[(size_t)i].cx = rc.right - rc.left;
		sizes[(size_t)i].cy = rc.bottom - rc.top;
	}

	::SelectObject(dc, old);
	::DeleteObject(font);
	::ReleaseDC(NULL, dc);
	return sizes;
}

static int test_layout_at_dpi(UINT dpi, const wchar_t* const labels[10])
{
	auto specs = SM_GetDefaultToolbarSpecs();
	auto textSizes = MeasureLabels(labels, dpi);
	std::vector<ToolbarItemLayout> items;
	int totalWidth = 0, barHeight = 0;

	ComputeToolbarLayout(specs, textSizes, dpi, items, totalWidth, barHeight);
	CHECK(items.size() == specs.size());
	CHECK(totalWidth > 0 && barHeight > 0);

	int prevRight = 0;
	int buttonCount = 0;
	for (size_t i = 0; i < items.size(); ++i) {
		const auto& it = items[i];
		CHECK(it.bounds.left >= prevRight);
		CHECK(it.bounds.right > it.bounds.left);
		CHECK(it.bounds.bottom > it.bounds.top);
		CHECK(it.bounds.bottom <= barHeight);
		prevRight = it.bounds.right;

		if (it.kind == ToolbarItemKind::Button) {
			buttonCount++;
			CHECK(it.iconRect.left >= it.bounds.left);
			CHECK(it.iconRect.right <= it.bounds.right);
			CHECK(it.iconRect.top >= it.bounds.top);
			CHECK(it.iconRect.bottom <= it.bounds.bottom);
			CHECK(it.textRect.left >= it.iconRect.right);
			CHECK(it.textRect.right <= it.bounds.right);
			CHECK(it.textRect.top >= it.bounds.top);
			CHECK(it.textRect.bottom <= it.bounds.bottom);

			int hit = HitTestToolbarItem(items, (it.bounds.left + it.bounds.right) / 2,
				(it.bounds.top + it.bounds.bottom) / 2);
			CHECK(hit == (int)i);
		} else {
			int hit = HitTestToolbarItem(items, (it.bounds.left + it.bounds.right) / 2,
				(it.bounds.top + it.bounds.bottom) / 2);
			CHECK(hit == -1);
		}
	}
	CHECK(buttonCount == 10);
	CHECK(totalWidth > prevRight);
	CHECK(HitTestToolbarItem(items, -10, -10) == -1);
	CHECK(HitTestToolbarItem(items, totalWidth + 100, 5) == -1);
	return 1;
}

int main()
{
	static const wchar_t* const kEnLabels[10] = {
		L"Open", L"Reload", L"Zoom Full", L"Zoom In", L"Zoom Out",
		L"Free Space", L"Run or Open", L"Delete", L"Setup", L"About"
	};
	static const wchar_t* const kFrLabels[10] = {
		L"Ouvrir", L"Actualiser", L"Vue globale", L"Zoom +", L"Zoom −",
		L"Espace libre", L"Exécuter", L"Supprimer", L"Options", L"À propos"
	};

	if (!test_layout_at_dpi(96, kEnLabels)) return 1;
	if (!test_layout_at_dpi(144, kEnLabels)) return 1;
	if (!test_layout_at_dpi(180, kEnLabels)) return 1;
	if (!test_layout_at_dpi(192, kEnLabels)) return 1;
	if (!test_layout_at_dpi(240, kEnLabels)) return 1;
	if (!test_layout_at_dpi(180, kFrLabels)) return 1;

	auto specs = SM_GetDefaultToolbarSpecs();
	std::vector<ToolbarItemLayout> items96, items144, items192;
	int w96 = 0, h96 = 0, w144 = 0, h144 = 0, w192 = 0, h192 = 0;

	ComputeToolbarLayout(specs, MeasureLabels(kEnLabels, 96), 96, items96, w96, h96);
	ComputeToolbarLayout(specs, MeasureLabels(kEnLabels, 144), 144, items144, w144, h144);
	ComputeToolbarLayout(specs, MeasureLabels(kEnLabels, 192), 192, items192, w192, h192);

	CHECK(h144 > h96 && h192 > h144);
	CHECK(w144 > w96 && w192 > w144);
	CHECK(items144[0].iconRect.right - items144[0].iconRect.left == 24);
	CHECK(items192[0].iconRect.right - items192[0].iconRect.left == 32);

	printf("ToolbarLayout_test passed successfully.\n");
	return 0;
}
