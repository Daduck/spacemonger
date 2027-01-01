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

static int test_fit(const std::vector<ToolbarItemLayout>& full, int width, UINT dpi,
	const wchar_t* const labels[10])
{
	std::vector<ToolbarItemLayout> visible;
	const int noticeWidth = SM_ScaleForDpi(140, dpi);
	for (int available : { width + noticeWidth + 32, width, width / 2, 200, 80 }) {
		for (int requested : { 0, noticeWidth }) {
			RECT notice = FitToolbarLayout(full, dpi, available, requested, visible);
			CHECK(!visible.empty());
			if (requested) {
				CHECK(notice.left >= 0 && notice.right <= available && !IsRectEmpty(&notice));
				CHECK(notice.left > visible.back().bounds.right);
				CHECK(HitTestToolbarItem(visible, notice.left, notice.top) == -1);
			} else CHECK(IsRectEmpty(&notice));
			for (size_t i = 0; i < visible.size(); ++i) {
				const auto& item = visible[i];
				const RECT& r = item.bounds;
				CHECK(r.left >= 0 && r.right <= available && r.left < r.right);
				if (i) CHECK(visible[i - 1].bounds.right < r.left);
				if (item.kind == ToolbarItemKind::Separator) continue;
				CHECK(HitTestToolbarItem(visible, (r.left + r.right) / 2, (r.top + r.bottom) / 2) == (int)i);
				if (item.kind == ToolbarItemKind::Overflow) {
					CHECK(i == visible.size() - 1);
					CHECK(!i || visible[i - 1].kind == ToolbarItemKind::Button);
				} else CHECK(item.commandId == full[i].commandId);
			}
			if (available >= width + requested) {
				CHECK(visible.size() == full.size());
				CHECK(visible.back().commandId == ID_APP_ABOUT);
			} else {
				CHECK(visible.back().kind == ToolbarItemKind::Overflow);
				// The popup starts at the index occupied by the overflow button.
				size_t first = visible.size() - 1;
				BOOL enabled[10], checked[10]{};
				for (int i = 0; i < 10; ++i) enabled[i] = i != 7;
				checked[5] = TRUE;
				HMENU menu = CreatePopupMenu();
				CHECK(menu);
				FillToolbarOverflowMenu(menu, SM_GetDefaultToolbarSpecs(), first, labels, enabled, checked);
				for (size_t i = 0; i < full.size(); ++i) {
					const auto& item = full[i];
					if (item.kind != ToolbarItemKind::Button) continue;
					UINT state = GetMenuState(menu, item.commandId, MF_BYCOMMAND);
					CHECK((state != (UINT)-1) == (i >= first));
					if (i < first) continue;
					CHECK(((state & MF_GRAYED) != 0) == (item.commandId == ID_FILE_DELETE));
					CHECK(((state & MF_CHECKED) != 0) == (item.commandId == ID_VIEW_FREE));
					wchar_t text[64]{};
					CHECK(GetMenuStringW(menu, item.commandId, text, 64, MF_BYCOMMAND) > 0);
					CHECK(!wcscmp(text, labels[item.iconIndex]));
				}
				DestroyMenu(menu);
			}
		}
	}
	// Resize through each breakpoint, including one pixel either side of
	// the last full button. A release in the gap must never run a command.
	for (int available = 1; available <= width + noticeWidth + 4; ++available) {
		const RECT notice = FitToolbarLayout(full, dpi, available, noticeWidth, visible);
		CHECK(!visible.empty());
		const auto& last = visible.back();
		CHECK(last.bounds.left >= 0 && last.bounds.right <= available);
		CHECK(last.bounds.left < last.bounds.right);
		CHECK(HitTestToolbarItem(visible, last.bounds.right - 1, last.bounds.top) == (int)visible.size() - 1);
		CHECK(HitTestToolbarItem(visible, last.bounds.right, last.bounds.top) == -1);
		CHECK(HitTestToolbarItem(visible, last.bounds.left, last.bounds.bottom) == -1);
		if (!IsRectEmpty(&notice)) {
			CHECK(last.bounds.right < notice.left);
			CHECK(HitTestToolbarItem(visible, notice.left, notice.top) == -1);
		}
	}
	FitToolbarLayout(full, dpi, 0, noticeWidth, visible);
	CHECK(visible.empty());
	return 1;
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
	CHECK(test_fit(items, totalWidth, dpi, labels));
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
	if (!test_layout_at_dpi(384, kFrLabels)) return 1;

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
