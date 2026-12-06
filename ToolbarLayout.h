#ifndef TOOLBAR_LAYOUT_H
#define TOOLBAR_LAYOUT_H

#include <windows.h>
#include "DpiUtil.h"
#include "resource.h"

#ifndef ID_FILE_OPEN
#define ID_FILE_OPEN 0xE101
#endif
#ifndef ID_APP_ABOUT
#define ID_APP_ABOUT 0xE140
#endif

#ifdef bool
#pragma push_macro("bool")
#undef bool
#include <vector>
#include <algorithm>
#pragma pop_macro("bool")
#else
#include <vector>
#include <algorithm>
#endif

enum class ToolbarItemKind {
	Button,
	Separator,
};

struct ToolbarItemSpec {
	ToolbarItemKind kind;
	UINT commandId;
	int iconIndex;
	bool isToggle;
};

struct ToolbarItemLayout {
	ToolbarItemKind kind;
	UINT commandId;
	int iconIndex;
	RECT bounds;
	RECT iconRect;
	RECT textRect;
};

inline std::vector<ToolbarItemSpec> SM_GetDefaultToolbarSpecs()
{
	return {
		{ ToolbarItemKind::Button,    ID_FILE_OPEN,       0, false },
		{ ToolbarItemKind::Button,    ID_FILE_REFRESH,    1, false },
		{ ToolbarItemKind::Separator, 0,                 -1, false },
		{ ToolbarItemKind::Button,    ID_VIEW_ZOOM_FULL,  2, false },
		{ ToolbarItemKind::Button,    ID_VIEW_ZOOM_IN,    3, false },
		{ ToolbarItemKind::Button,    ID_VIEW_ZOOM_OUT,   4, false },
		{ ToolbarItemKind::Separator, 0,                 -1, false },
		{ ToolbarItemKind::Button,    ID_VIEW_FREE,       5, true  },
		{ ToolbarItemKind::Separator, 0,                 -1, false },
		{ ToolbarItemKind::Button,    ID_FILE_RUN,        6, false },
		{ ToolbarItemKind::Button,    ID_FILE_DELETE,     7, false },
		{ ToolbarItemKind::Separator, 0,                 -1, false },
		{ ToolbarItemKind::Button,    ID_SETTINGS,        8, false },
		{ ToolbarItemKind::Separator, 0,                 -1, false },
		{ ToolbarItemKind::Button,    ID_APP_ABOUT,       9, false },
	};
}

inline void ComputeToolbarLayout(
	const std::vector<ToolbarItemSpec>& specs,
	const std::vector<SIZE>& textSizes,
	UINT dpi,
	std::vector<ToolbarItemLayout>& outItems,
	int& outTotalWidth,
	int& outBarHeight)
{
	outItems.clear();
	if (dpi == 0) dpi = 96;

	const int iconW = SM_ScaleForDpi(16, dpi);
	const int iconH = SM_ScaleForDpi(15, dpi);
	const int barPadX = SM_ScaleForDpi(3, dpi);
	const int barPadY = SM_ScaleForDpi(2, dpi);
	const int btnPadLeft = SM_ScaleForDpi(5, dpi);
	const int btnPadRight = SM_ScaleForDpi(8, dpi);
	const int btnPadY = SM_ScaleForDpi(3, dpi);
	const int iconTextGap = SM_ScaleForDpi(4, dpi);
	const int itemGap = SM_ScaleMin1(1, dpi);
	const int sepWidth = SM_ScaleForDpi(6, dpi);
	const int sepInsetY = SM_ScaleForDpi(2, dpi);
	const int bottomLine = SM_ScaleMin1(1, dpi);

	int maxTextH = 0;
	for (const auto& spec : specs) {
		if (spec.kind == ToolbarItemKind::Button &&
			spec.iconIndex >= 0 &&
			(size_t)spec.iconIndex < textSizes.size()) {
			maxTextH = (std::max)(maxTextH, (int)textSizes[(size_t)spec.iconIndex].cy);
		}
	}

	const int minBtnHeight = SM_ScaleForDpi(24, dpi);
	const int btnHeight = (std::max)(minBtnHeight, (std::max)(iconH, maxTextH) + 2 * btnPadY);
	outBarHeight = btnHeight + 2 * barPadY + bottomLine;

	int x = barPadX;
	for (const auto& spec : specs) {
		ToolbarItemLayout item{};
		item.kind = spec.kind;
		item.commandId = spec.commandId;
		item.iconIndex = spec.iconIndex;

		if (spec.kind == ToolbarItemKind::Separator) {
			item.bounds.left = x;
			item.bounds.top = barPadY + sepInsetY;
			item.bounds.right = x + sepWidth;
			item.bounds.bottom = barPadY + btnHeight - sepInsetY;
			x += sepWidth + itemGap;
		} else {
			SIZE ts = { 0, 0 };
			if (spec.iconIndex >= 0 && (size_t)spec.iconIndex < textSizes.size()) {
				ts = textSizes[(size_t)spec.iconIndex];
			}
			int textW = ts.cx > 0 ? (int)ts.cx : 0;
			int textH = ts.cy > 0 ? (int)ts.cy : 0;
			int btnW = btnPadLeft + iconW + (textW > 0 ? iconTextGap + textW : 0) + btnPadRight;

			item.bounds.left = x;
			item.bounds.top = barPadY;
			item.bounds.right = x + btnW;
			item.bounds.bottom = barPadY + btnHeight;

			item.iconRect.left = item.bounds.left + btnPadLeft;
			item.iconRect.top = item.bounds.top + (btnHeight - iconH) / 2;
			item.iconRect.right = item.iconRect.left + iconW;
			item.iconRect.bottom = item.iconRect.top + iconH;

			item.textRect.left = item.iconRect.right + (textW > 0 ? iconTextGap : 0);
			item.textRect.top = item.bounds.top + (btnHeight - textH) / 2;
			item.textRect.right = item.bounds.right - btnPadRight;
			item.textRect.bottom = item.textRect.top + textH;

			x += btnW + itemGap;
		}

		outItems.push_back(item);
	}

	outTotalWidth = x + barPadX;
}

inline int HitTestToolbarItem(const std::vector<ToolbarItemLayout>& items, int x, int y)
{
	for (size_t i = 0; i < items.size(); ++i) {
		if (items[i].kind != ToolbarItemKind::Button) continue;
		const RECT& r = items[i].bounds;
		if (x >= r.left && x < r.right && y >= r.top && y < r.bottom) {
			return (int)i;
		}
	}
	return -1;
}

#endif // TOOLBAR_LAYOUT_H
