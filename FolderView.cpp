#include "stdafx.h"
#include "spacemonger.h"
#include "FolderView.h"
#include "AsyncScanEngine.h"
#include "MainFrm.h"
#include "CommandPolicy.h"
#include "TipWnd.h"
#include "PathUtil.h"
#include "Lang.h"
#include "UnicodeFontFallback.h"
#include "DpiUtil.h"
#include <algorithm>

IMPLEMENT_DYNCREATE(CFolderView, CFreeView)

static COLORREF BoxColors[] = {
	PALETTERGB(0xFF, 0x7F, 0x7F),
	PALETTERGB(0xFF, 0xBF, 0x7F),
	PALETTERGB(0xFF, 0xFF, 0x00),
	PALETTERGB(0x7F, 0xFF, 0x7F),
	PALETTERGB(0x7F, 0xFF, 0xFF),
	PALETTERGB(0xBF, 0xBF, 0xFF),
	PALETTERGB(0xBF, 0xBF, 0xBF),
	PALETTERGB(0xFF, 0x7F, 0xFF),

	PALETTERGB(0xFF, 0xBF, 0xBF),
	PALETTERGB(0xFF, 0xDF, 0xBF),
	PALETTERGB(0xFF, 0xFF, 0xBF),
	PALETTERGB(0xBF, 0xFF, 0xBF),
	PALETTERGB(0xDF, 0xFF, 0xFF),
	PALETTERGB(0xDF, 0xDF, 0xFF),
	PALETTERGB(0xDF, 0xDF, 0xDF),
	PALETTERGB(0xFF, 0xBF, 0xFF),

	PALETTERGB(0xBF, 0x7F, 0x7F),
	PALETTERGB(0xBF, 0x9F, 0x5F),
	PALETTERGB(0xBF, 0xBF, 0x3F),
	PALETTERGB(0x7F, 0xBF, 0x7F),
	PALETTERGB(0x7F, 0xBF, 0xBF),
	PALETTERGB(0x9F, 0x9F, 0xFF),
	PALETTERGB(0x9F, 0x9F, 0x9F),
	PALETTERGB(0xBF, 0x7F, 0xBF),

	PALETTERGB(0x00, 0x00, 0x00),
	PALETTERGB(0xFF, 0xFF, 0xFF),
};

// These colors are used for specifically-chosen folder colors.
static COLORREF FixedColors[] = {
	PALETTERGB(0xFF, 0xFF, 0xFF),
	PALETTERGB(0xBF, 0xBF, 0xBF),
	PALETTERGB(0x7F, 0x7F, 0x7F),

	PALETTERGB(0xFF, 0x7F, 0x7F),
	PALETTERGB(0xFF, 0xBF, 0x7F),
	PALETTERGB(0xFF, 0xFF, 0x00),
	PALETTERGB(0x7F, 0xFF, 0x7F),
	PALETTERGB(0x7F, 0xFF, 0xFF),
	PALETTERGB(0xBF, 0xBF, 0xFF),
	PALETTERGB(0xFF, 0x7F, 0xFF),

	PALETTERGB(0xFF, 0xFF, 0xFF),
	PALETTERGB(0xFF, 0xFF, 0xFF),
	PALETTERGB(0xBF, 0xBF, 0xBF),

	PALETTERGB(0xFF, 0x9F, 0x9F),
	PALETTERGB(0xFF, 0xDF, 0xBF),
	PALETTERGB(0xFF, 0xFF, 0xBF),
	PALETTERGB(0xBF, 0xFF, 0xBF),
	PALETTERGB(0xDF, 0xFF, 0xFF),
	PALETTERGB(0xDF, 0xDF, 0xFF),
	PALETTERGB(0xFF, 0xBF, 0xFF),

	PALETTERGB(0xBF, 0xBF, 0xBF),
	PALETTERGB(0x7F, 0x7F, 0x7F),
	PALETTERGB(0x3F, 0x3F, 0x3F),

	PALETTERGB(0xBF, 0x7F, 0x7F),
	PALETTERGB(0xBF, 0x9F, 0x9F),
	PALETTERGB(0xBF, 0xBF, 0x3F),
	PALETTERGB(0x7F, 0xBF, 0x7F),
	PALETTERGB(0x7F, 0xBF, 0xBF),
	PALETTERGB(0x9F, 0x9F, 0xFF),
	PALETTERGB(0xBF, 0x7F, 0xBF),
};

CFolderView::CFolderView()
{
	rootfolder = NULL;
	selected = NULL;
	zoomlevel = 0;
	showfreespace = 1;
	lastcur = NULL;
	m_nameTipFontChoice = NULL;
	m_dpi = 96;
	m_metrics = TreemapEngine::GetMetrics(96);
	m_backOldBitmap = NULL;
	m_backWidth = 0;
	m_backHeight = 0;
}

CFolderView::~CFolderView()
{
	ReleaseBackBuffer();
	m_layoutNodes.clear();
	for (size_t i = 0; i < m_unicodeFonts.size(); ++i)
		if (m_unicodeFonts[i] != NULL) ::DeleteObject(m_unicodeFonts[i]);
}

BEGIN_MESSAGE_MAP(CFolderView, CFreeView)
	//{{AFX_MSG_MAP(CFolderView)
	ON_WM_SIZE()
	ON_WM_LBUTTONDOWN()
	ON_WM_LBUTTONDBLCLK()
	ON_WM_RBUTTONUP()
	ON_WM_CREATE()
	ON_WM_DESTROY()
	ON_WM_MOUSEMOVE()
	ON_WM_ERASEBKGND()
	ON_WM_PAINT()
	//}}AFX_MSG_MAP
	ON_UPDATE_COMMAND_UI_RANGE(100, 41000, OnIgnoreUpdate)
END_MESSAGE_MAP()

void CFolderView::ReleaseBackBuffer(void)
{
	if (m_backDC.m_hDC != NULL) {
		if (m_backOldBitmap != NULL) {
			::SelectObject(m_backDC.m_hDC, m_backOldBitmap);
			m_backOldBitmap = NULL;
		}
		m_backBitmap.DeleteObject();
		m_backDC.DeleteDC();
	}
	m_backWidth = 0;
	m_backHeight = 0;
}

void CFolderView::RecreateFonts(void)
{
	UINT monitorDpi = SM_GetWindowDpi(m_hWnd);
	m_dpi = SM_ComputeEffectiveDpi(monitorDpi, theApp.m_settings.ui_scale);
	m_metrics = TreemapEngine::GetMetrics((int)m_dpi);

	if (minifont.m_hObject != NULL) minifont.DeleteObject();
	for (size_t i = 0; i < m_unicodeFonts.size(); ++i)
		if (m_unicodeFonts[i] != NULL) ::DeleteObject(m_unicodeFonts[i]);
	m_unicodeFonts.clear();

	const int fontHeight = -SM_ScaleForDpi(9, m_dpi);
	if (m_dpi <= 108) {
		minifont.CreateFont(fontHeight, 0, 0, 0, FW_NORMAL, 0, 0, 0, ANSI_CHARSET,
			OUT_RASTER_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
			VARIABLE_PITCH | FF_SWISS, L"Small Fonts");
	} else {
		minifont.CreateFont(fontHeight, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
			OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
			DEFAULT_PITCH | FF_SWISS, L"Tahoma");
	}

	// Keep the classic bitmap face at 96 DPI and crisp Tahoma above 96 DPI as the
	// first choice. Check Unicode-capable system families when needed.
	m_unicodeFonts = SM_CreateUnicodeFallbackFonts(fontHeight);

	if (::IsWindow(m_nametipwnd.m_hWnd)) {
		m_nameTipFontChoice = NULL;
		m_nametipwnd.SetVPadding(0);
		m_nametipwnd.SetHPadding(SM_ScaleMin1(1, m_dpi));
		SetNameTipFont((HFONT)minifont.GetSafeHandle());
	}
	if (::IsWindow(m_infotipwnd.m_hWnd)) {
		HFONT infoFont = SM_CreateUiFontForDpi(m_dpi, 9);
		if (infoFont != NULL) {
			::SendMessageW(m_infotipwnd.m_hWnd, WM_SETFONT, (WPARAM)infoFont, FALSE);
		}
	}
}

void CFolderView::OnDpiChanged(UINT newDpi)
{
	UINT monitorDpi = (newDpi != 0) ? newDpi : SM_GetWindowDpi(m_hWnd);
	m_dpi = SM_ComputeEffectiveDpi(monitorDpi, theApp.m_settings.ui_scale);
	RecreateFonts();
	ReleaseBackBuffer();
	OnSize(0, m_width, m_height);
	if (::IsWindow(m_hWnd)) {
		InvalidateRect(NULL, FALSE);
	}
}

void CFolderView::SetNameTipFont(HFONT font)
{
	if (!::IsWindow(m_nametipwnd.m_hWnd) || font == NULL || font == m_nameTipFontChoice)
		return;
	LOGFONTW logfont;
	if (::GetObjectW(font, sizeof(logfont), &logfont) != sizeof(logfont)) return;
	HFONT ownedFont = ::CreateFontIndirectW(&logfont);
	if (ownedFont == NULL) return;
	::SendMessageW(m_nametipwnd.m_hWnd, WM_SETFONT, (WPARAM)ownedFont, TRUE);
	m_nameTipFontChoice = font;
}

BOOL CFolderView::OnWndMsg(UINT message, WPARAM wParam, LPARAM lParam, LRESULT *pResult)
{
	if (message == 0x02E0 /* WM_DPICHANGED */) {
		OnDpiChanged(HIWORD(wParam));
		if (pResult != NULL) *pResult = 0;
		return TRUE;
	}

	if (::IsWindow(m_infotipwnd.m_hWnd)) {
		MSG msg;
		msg.message = message;
		msg.wParam = wParam;
		msg.lParam = lParam;
		msg.hwnd = m_hWnd;
		m_infotipwnd.ReflectMessage(&msg);
	}
	if (::IsWindow(m_nametipwnd.m_hWnd)) {
		MSG msg;
		msg.message = message;
		msg.wParam = wParam;
		msg.lParam = lParam;
		msg.hwnd = m_hWnd;
		m_nametipwnd.ReflectMessage(&msg);
	}
	return CFreeView::OnWndMsg(message, wParam, lParam, pResult);
}

int CFolderView::OnCreate(LPCREATESTRUCT lpCreateStruct) 
{
	if (CFreeView::OnCreate(lpCreateStruct) == -1)
		return -1;
	if (!m_infotipwnd.CreateEz(this, 64, 64)) return -1;
	if (!m_nametipwnd.CreateEz(this, 64, 64)) return -1;
	
	constexpr int colorCount = _countof(BoxColors);
	LOGPALETTE *logpalette = (LOGPALETTE *)malloc(sizeof(LOGPALETTE) + (colorCount - 1) * sizeof(PALETTEENTRY));
	if (logpalette == nullptr) return -1;
	logpalette->palVersion = 0x300;
	logpalette->palNumEntries = colorCount;
	for (int i = 0; i < colorCount; i++) {
		logpalette->palPalEntry[i].peFlags = 0;
		logpalette->palPalEntry[i].peRed = GetRValue(BoxColors[i]);
		logpalette->palPalEntry[i].peGreen = GetGValue(BoxColors[i]);
		logpalette->palPalEntry[i].peBlue = GetBValue(BoxColors[i]);
	}
	BOOL created = m_palette.CreatePalette(logpalette);
	free(logpalette);
	if (!created) return -1;

	black.CreateSolidBrush(RGB(0x00, 0x00, 0x00));
	white.CreateSolidBrush(RGB(0xFF, 0xFF, 0xFF));

	RecreateFonts();

	m_infotipwnd.SetAutoShow(1);
	m_infotipwnd.SetAutoPos(1);
	m_infotipwnd.SetShowDelay(theApp.m_settings.infotip_delay);
	m_infotipwnd.EnableWindow(0);

	m_nametipwnd.SetAutoShow(1);
	m_nametipwnd.SetShowDelay(theApp.m_settings.nametip_delay);
	m_nametipwnd.SetVPadding(0);
	m_nametipwnd.SetHPadding(SM_ScaleMin1(1, m_dpi));
	m_nametipwnd.EnableWindow(0);

	return 0;
}

void CFolderView::OnDestroy() 
{
	ReleaseBackBuffer();
	m_palette.DeleteObject();
	black.DeleteObject();
	white.DeleteObject();
	minifont.DeleteObject();

	m_infotipwnd.DestroyWindow();
	m_nametipwnd.DestroyWindow();
	if (m_tipIcon != NULL) { ::DestroyIcon(m_tipIcon); m_tipIcon = NULL; }

	CFreeView::OnDestroy();
}

const TreemapNode *CFolderView::GetDisplayFolderFromPoint(const CPoint &point)
{
	return TreemapEngine::HitTestItem(m_layoutNodes, point.x, point.y, (int)m_dpi);
}

const TreemapNode *CFolderView::GetContainerDisplayFolderFromPoint(const CPoint &point)
{
	return TreemapEngine::HitTestContainer(m_layoutNodes, point.x, point.y);
}

void CFolderView::HighlightPathAtPoint(const CPoint &point)
{
	BOOL changed = FALSE;

	for (auto &cur : m_layoutNodes) {
		if (cur.name != NULL && !cur.IsSpecial()) {
			BOOL inside = point.x > cur.x && point.y > cur.y
				&& point.x < cur.x + cur.w && point.y < cur.y + cur.h;
			if (inside && !(cur.flags & TREEMAP_FLAG_HOVER)) {
				cur.flags |= TREEMAP_FLAG_HOVER;
				changed = TRUE;
			}
			else if (!inside && (cur.flags & TREEMAP_FLAG_HOVER)) {
				cur.flags &= ~TREEMAP_FLAG_HOVER;
				changed = TRUE;
			}
		}
	}

	// Nodes can't be redrawn in isolation: a folder's minimal draw clears its
	// interior, erasing every descendant already on screen. Repaint through
	// the double-buffered OnPaint instead. Hover only changes pixels when
	// rollover boxes are enabled, so skip the repaint otherwise.
	if (changed && theApp.m_settings.rollover_box) {
		InvalidateRect(NULL, FALSE);
		UpdateWindow();
	}
}

void CFolderView::OnLButtonDown(UINT flags, CPoint point)
{
	const TreemapNode *cur = GetDisplayFolderFromPoint(point);
	SelectFolder(cur);
}

void CFolderView::OnLButtonDblClk(UINT flags, CPoint point)
{
	const TreemapNode *cur = GetDisplayFolderFromPoint(point);
	if (!cur || !cur->source || cur->IsSpecial()) return;
	if (cur->IsFolder()) {
		ZoomIn(cur);
	} else {
		// The second click can land on a different file than the first.
		SelectFolder(cur);
		RunSelectedFile();
	}
}

void CFolderView::RunSelectedFile()
{
	theApp.OnFileRun();
}

void CFolderView::OnMouseMove(UINT nFlags, CPoint point)
{
	if (nFlags != 0) return;

	const TreemapNode *cur = GetDisplayFolderFromPoint(point);

	if (cur != lastcur) {
		HighlightPathAtPoint(point);
		if (theApp.m_settings.show_info_tips)
			SetupInfoTip(cur);
		if (theApp.m_settings.show_name_tips)
			SetupNameTip(cur);
		lastcur = cur;
	}
}

CString FormatDiskSize(ui64 size)
{
	const wchar_t* units[] = {CurLang->bytes, CurLang->kb, CurLang->mb,
		CurLang->gb, CurLang->tb, CurLang->pb};
	ui64 divisor = 1;
	size_t unit = 0;
	while (unit + 1 < _countof(units) && size / divisor >= 1024) {
		divisor *= 1024;
		++unit;
	}
	CString formatted;
	formatted.Format(CurLang->size_format, (ui32)(size / divisor),
		(ui32)((size % divisor) * 10 / divisor), units[unit]);
	return formatted;
}

static void PrintDate(CString &string, ui64 time)
{
	if (time == 0) return;

	FILETIME ft;
	ft.dwLowDateTime = (DWORD)time;
	ft.dwHighDateTime = (DWORD)(time >> 32);

	FILETIME lft;
	SYSTEMTIME st;
	if (!FileTimeToLocalFileTime(&ft, &lft) || !FileTimeToSystemTime(&lft, &st)) return;

	wchar_t date[64], timebuf[64];
	if (!GetDateFormatW(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &st, NULL, date, _countof(date))
		|| !GetTimeFormatW(LOCALE_USER_DEFAULT, TIME_NOSECONDS, &st, NULL, timebuf, _countof(timebuf))) return;

	string += date;
	string += L" ";
	string += timebuf;
}

void CFolderView::SetInfoTipIcon(HICON icon)
{
	if (icon == m_tipIcon) return;
	m_infotipwnd.SetIcon(icon, 1);
	if (m_tipIcon) ::DestroyIcon(m_tipIcon);
	m_tipIcon = icon;
}

void CFolderView::ResetTips()
{
	lastcur = nullptr;
	if (::IsWindow(m_infotipwnd.m_hWnd)) {
		m_infotipwnd.EnableWindow(FALSE);
		SetInfoTipIcon(nullptr);
	}
	if (::IsWindow(m_nametipwnd.m_hWnd)) m_nametipwnd.EnableWindow(FALSE);
}

void CFolderView::SetupInfoTip(const TreemapNode *cur)
{
	m_infotipwnd.EnableWindow(0);

	if (cur == NULL || cur->source == NULL || cur->name == NULL || cur->IsSpecial()) {
		SetInfoTipIcon(nullptr);
		return;
	}

	std::wstring widePath = BuildItemPathW(cur);
	std::wstring path = BuildContainerPathW(cur);
	CString string;

	if (theApp.m_settings.infotip_flags & TIP_PATH)
		string += path.c_str();
	if (theApp.m_settings.infotip_flags & TIP_NAME)
		string += cur->source->names[cur->index];
	if (theApp.m_settings.infotip_flags & (TIP_NAME|TIP_PATH))
		string += '\n';
	if (theApp.m_settings.infotip_flags & TIP_SIZE) {
		if (!cur->IsFolder()) {
			string += CurLang->logical_size;
			string += FormatDiskSize(cur->source->actualsizes[cur->index]);
			string += L"\n";
		}
		string += CurLang->disk_size;
		string += FormatDiskSize(cur->source->sizes[cur->index]);
	}
	WIN32_FILE_ATTRIBUTE_DATA info{};
	if ((theApp.m_settings.infotip_flags & TIP_ATTRIB)
		&& GetFileAttributesExW(widePath.c_str(), GetFileExInfoStandard, &info)) {
		if ((theApp.m_settings.infotip_flags & TIP_SIZE)
			&& info.dwFileAttributes != 0) string += L"  /  ";
		if (info.dwFileAttributes & FILE_ATTRIBUTE_ARCHIVE)			string += L" ", string += CurLang->attribnames[0];
		if (info.dwFileAttributes & FILE_ATTRIBUTE_COMPRESSED)		string += L" ", string += CurLang->attribnames[1];
		if (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)		string += L" ", string += CurLang->attribnames[2];
		if (info.dwFileAttributes & FILE_ATTRIBUTE_ENCRYPTED)		string += L" ", string += CurLang->attribnames[3];
		if (info.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN)			string += L" ", string += CurLang->attribnames[4];
		if (info.dwFileAttributes & FILE_ATTRIBUTE_OFFLINE)			string += L" ", string += CurLang->attribnames[5];
		if (info.dwFileAttributes & FILE_ATTRIBUTE_READONLY)		string += L" ", string += CurLang->attribnames[6];
		if (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)	string += L" ", string += CurLang->attribnames[7];
		if (info.dwFileAttributes & FILE_ATTRIBUTE_SPARSE_FILE)		string += L" ", string += CurLang->attribnames[8];
		if (info.dwFileAttributes & FILE_ATTRIBUTE_SYSTEM)			string += L" ", string += CurLang->attribnames[9];
		if (info.dwFileAttributes & FILE_ATTRIBUTE_TEMPORARY)		string += L" ", string += CurLang->attribnames[10];
	}
	if (theApp.m_settings.infotip_flags & (TIP_ATTRIB|TIP_SIZE))
		string += '\n';
	if (theApp.m_settings.infotip_flags & TIP_DATE) {
		PrintDate(string, cur->source->times[cur->index]);
	}
	if (theApp.m_settings.infotip_flags & TIP_ICON) {
		SHFILEINFOW fileinfo{};
		SHGetFileInfoW(widePath.c_str(), 0, &fileinfo, sizeof(fileinfo), SHGFI_ICON);
		SetInfoTipIcon(fileinfo.hIcon);
		m_infotipwnd.SetIconPos(TW_LEFT);
	} else {
		SetInfoTipIcon(nullptr);
	}

	string.TrimRight(L"\n");
	if (string.IsEmpty() && !m_tipIcon) return;
	m_infotipwnd.SetWindowText(string);
	m_infotipwnd.AutoSize();
	m_infotipwnd.EnableWindow(1);
	m_infotipwnd.RedrawWindow();
}

void CFolderView::SetupNameTip(const TreemapNode *cur)
{
	m_nametipwnd.EnableWindow(0);

	if (cur == NULL || cur->name == NULL || cur->IsSpecial()) return;

	CDC *pDC = GetDC();
	int len = (int)wcslen(cur->name);
	HFONT nameFont = SM_SelectFontForText(pDC->GetSafeHdc(),
		(HFONT)minifont.GetSafeHandle(), m_unicodeFonts, cur->name, len);
	HGDIOBJ oldFont = ::SelectObject(pDC->GetSafeHdc(), nameFont);
	SetNameTipFont(nameFont);
	pDC->SetBkMode(TRANSPARENT);
	pDC->SetTextAlign(TA_LEFT | TA_TOP | TA_NOUPDATECP);
	pDC->SelectPalette(&m_palette, 0);

	int tx, ty, failed = 0;
	CSize size;
	::GetTextExtentPoint32W(pDC->GetSafeHdc(), cur->name, len, &size);
	::SelectObject(pDC->GetSafeHdc(), oldFont);

	int x = cur->x, y = cur->y, w = cur->w + 1, h = cur->h + 1;
	if (size.cx > w - m_metrics.textPadX) tx = x + m_metrics.textPadX;
	else if (cur->flags & 1) tx = x + m_metrics.textPadX, failed++;
	else tx = x + (w - size.cx) / 2, failed++;
	if (size.cy > h - m_metrics.textPadX) ty = y + m_metrics.textPadY;
	else if (cur->flags & 1) ty = y + m_metrics.textPadY, failed++;
	else ty = y + (h - size.cy) / 2, failed++;
	if (failed == 2) {
		ReleaseDC(pDC);
		return;
	}

	if (!(cur->flags & 1) && h >= m_metrics.detailMinH && w >= m_metrics.detailMinW)
		ty -= m_metrics.lineHeight;

	if (selected == cur) {
		m_nametipwnd.SetBgColor(RGB(0,0,0));
		m_nametipwnd.SetTextColor(RGB(255,255,255));
	}
	else if (cur->flags & 4) {
		m_nametipwnd.SetBgColor(BoxColors[(cur->depth & 7) + 8]);
		m_nametipwnd.SetTextColor(RGB(0,0,0));
	}
	else {
		m_nametipwnd.SetBgColor(BoxColors[cur->depth & 7]);
		m_nametipwnd.SetTextColor(RGB(0,0,0));
	}
	::SetWindowTextW(m_nametipwnd.m_hWnd, cur->name);
	m_nametipwnd.AutoSize();
	m_nametipwnd.MoveWindow(this, tx - m_metrics.textPadX, ty - m_metrics.textPadY);
	m_nametipwnd.PushOnScreen();

	ReleaseDC(pDC);
	m_nametipwnd.EnableWindow(1);
	m_nametipwnd.RedrawWindow();
}

static void AddMenuEntry(HMENU menu, UINT cmd = 0, const wchar_t *string = NULL,
	BOOL checked = 0, BOOL disabled = 0, BOOL bold = 0)
{
	MENUITEMINFO mii;
	mii.cbSize = sizeof(MENUITEMINFO);
	mii.fMask = MIIM_CHECKMARKS|MIIM_ID|MIIM_STATE|MIIM_TYPE;
	mii.fType = ((string != NULL) ? MFT_STRING : MFT_SEPARATOR);
	mii.fState = 0;
	if (bold) mii.fState |= MFS_DEFAULT;
	if (checked) mii.fState |= MFS_CHECKED;
	if (disabled) mii.fState |= MFS_GRAYED|MFS_DISABLED;
	mii.wID = cmd;
	mii.hSubMenu = NULL;
	mii.hbmpChecked = NULL;
	mii.hbmpUnchecked = NULL;
	mii.dwTypeData = (wchar_t *)string;
	if (string != NULL) mii.cch = (UINT)wcslen(string);
	else mii.cch = 0;

	::InsertMenuItem(menu, GetMenuItemCount(menu), TRUE, &mii);
}

HMENU CFolderView::CreateItemMenu()
{
	const auto* cur = selected;
	CSpaceMonger *app = (CSpaceMonger *)AfxGetApp();
	HMENU menu = ::CreatePopupMenu();
	::AddMenuEntry(menu, ID_VIEW_ZOOM_IN, CurLang->zoomin, 0, !IsSelectedAFolder(), (cur != NULL) && (cur->flags & 1) != 0);
	::AddMenuEntry(menu, ID_VIEW_ZOOM_OUT, CurLang->zoomout, 0, IsZoomFull(), 0);
	::AddMenuEntry(menu, ID_VIEW_ZOOM_FULL, CurLang->zoomfull, 0, IsZoomFull(), 0);
	::AddMenuEntry(menu);
	::AddMenuEntry(menu, ID_FILE_RUN, CurLang->run, 0, cur == NULL, (cur != NULL) && (cur->flags & 1) == 0);
	::AddMenuEntry(menu, ID_FILE_DELETE, CurLang->del, 0,
		!SM_CanDeleteSelection(app->m_settings.disable_delete, cur != NULL), 0);
	::AddMenuEntry(menu);
	::AddMenuEntry(menu, ID_FILE_OPEN, CurLang->opendrive, 0, 0, 0);
	::AddMenuEntry(menu, ID_FILE_REFRESH, CurLang->rescandrive, 0, !IsAnythingOpen(), 0);
	::AddMenuEntry(menu, ID_VIEW_FREE, CurLang->showfreespace, showfreespace, !IsAnythingOpen(), 0);
	::AddMenuEntry(menu);
	::AddMenuEntry(menu, ID_FILE_PROPERTIES, CurLang->properties, 0, cur == NULL, 0);
	return menu;
}

void CFolderView::OnRButtonUp(UINT flags, CPoint point)
{
	const TreemapNode *cur = GetDisplayFolderFromPoint(point);
	SelectFolder(cur);
	ClientToScreen(&point);

	bool showinfo = m_infotipwnd.IsWindowEnabled();
	bool showname = m_nametipwnd.IsWindowEnabled();
	m_infotipwnd.EnableWindow(0);
	m_nametipwnd.EnableWindow(0);

	HMENU menu = CreateItemMenu();
	::TrackPopupMenuEx(menu, TPM_LEFTALIGN|TPM_LEFTBUTTON|TPM_RIGHTBUTTON,
		point.x, point.y, theApp.m_mainframe->m_hWnd, NULL);
	::DestroyMenu(menu);

	if (showname) m_nametipwnd.EnableWindow(1);
	if (showinfo) m_infotipwnd.EnableWindow(1);
}

void CFolderView::SelectFolder(const TreemapNode *cur)
{
	if (cur == selected) return;

	selected = cur;

	// See HighlightPathAtPoint: nodes can't be redrawn in isolation.
	InvalidateRect(NULL, FALSE);
	UpdateWindow();
	UpdateTitleBar();
}

static ui32 PercentTenths(ui64 size, ui64 total)
{
	if (!total) return 0;
	if (size <= (~(ui64)0) / 1000)
		return (ui32)(std::min)(size * 1000 / total, (ui64)MAXDWORD);
	return (ui32)(std::min)(1000.0 * size / total, (double)MAXDWORD);
}

static CString GetSizeString(ui64 size, ui64 totalspace, BOOL percent)
{
	CString result;
	if (percent) {
		ui32 tenths = PercentTenths(size, totalspace);
		result.Format(CurLang->percent_format, tenths / 10, tenths % 10);
	} else {
		result = FormatDiskSize(size);
	}
	return result;
}

void CFolderView::UpdateTitleBar(void)
{
	CMainFrame *mainfrm = (CMainFrame *)GetTopLevelFrame();
	if (mainfrm == NULL) return;

	mainfrm->m_toolbar.UpdateButtonsForView(this);

	CFolderTree *ft = (CFolderTree *)GetDocument();
	if (ft == NULL || rootfolder == NULL) {
		mainfrm->SetWindowText(L"SpaceMonger");
		return;
	}

	CString title = L"";
	ui64 size;

	if (selected != NULL && selected->name != NULL) {
		title += ft->m_path;
		BuildTitleReverse(selected->source, title);
		title += selected->source->names[selected->index];
		size = selected->source->sizes[selected->index];
		title += L"  -  " + GetSizeString(size, ft->totalspace, 1)
			+ L"  -  " + GetSizeString(size, ft->totalspace, 0) + L"  -  ";
	}
	else if (rootfolder != NULL) {
		title += ft->m_path;
		BuildTitleReverse(rootfolder, title);
		if (rootfolder->parent == NULL) size = ft->totalspace; // Kludge
		else size = rootfolder->SizeTotal();
		title += L"  -  " + GetSizeString(size, ft->totalspace, 0)
			+ L" " + CurLang->total + L"  -  " + GetSizeString(ft->freespace, ft->freespace, 0)
			+ L" " + CurLang->free + L"  -  ";
	}

	title += L"SpaceMonger";

	mainfrm->SetWindowText(title);
}	

void CFolderView::BuildTitleReverse(CFolder *folder, CString &string)
{
	if (folder->parent != NULL)
		BuildTitleReverse(folder->parent, string);
	if (folder->parent == NULL) return;

	string += folder->parent->names[folder->parentindex];
	string += L"\\";
}

void CFolderView::BuildTitleReverseW(CFolder *folder, std::wstring& string)
{
	if (folder->parent != NULL)
		BuildTitleReverseW(folder->parent, string);
	if (folder->parent == NULL) return;

	PathUtil::AppendComponent(string, folder->parent->names[folder->parentindex]);
	if (!string.empty() && string.back() != L'\\')
		string += L'\\';
}

std::wstring CFolderView::BuildContainerPathW(const TreemapNode *folder)
{
	CFolderTree *tree = (CFolderTree *)GetDocument();
	std::wstring relativePath;

	if (folder != NULL)
		BuildTitleReverseW(folder->source, relativePath);

	return PathUtil::BuildWidePath(tree == NULL ? L"" : tree->m_path, relativePath, NULL);
}

std::wstring CFolderView::BuildItemPathW(const TreemapNode *folder)
{
	CFolderTree *tree = (CFolderTree *)GetDocument();
	std::wstring relativePath;
	const wchar_t *leafName = NULL;

	if (folder != NULL) {
		BuildTitleReverseW(folder->source, relativePath);
		if (folder->source != NULL && folder->index != (ui32)-1)
			leafName = folder->source->names[folder->index];
	}

	return PathUtil::BuildWidePath(tree == NULL ? L"" : tree->m_path, relativePath, leafName);
}

static inline COLORREF StripPaletteFlag(COLORREF c)
{
	return c & 0x00FFFFFF;
}

static inline void FillColorRect(HDC hdc, HBRUSH dcBrush, COLORREF col, int x, int y, int w, int h)
{
	if (w <= 0 || h <= 0) return;
	RECT rc = { x, y, x + w, y + h };
	::SetDCBrushColor(hdc, StripPaletteFlag(col));
	::FillRect(hdc, &rc, dcBrush);
}

static inline void FrameColorRect(HDC hdc, HBRUSH dcBrush, COLORREF col, int x, int y, int w, int h, int t)
{
	if (w <= 0 || h <= 0 || t <= 0) return;
	if (t * 2 >= w || t * 2 >= h) {
		FillColorRect(hdc, dcBrush, col, x, y, w, h);
		return;
	}
	::SetDCBrushColor(hdc, StripPaletteFlag(col));
	RECT r;
	r = { x, y, x + w, y + t };               ::FillRect(hdc, &r, dcBrush);
	r = { x, y + h - t, x + w, y + h };       ::FillRect(hdc, &r, dcBrush);
	r = { x, y + t, x + t, y + h - t };       ::FillRect(hdc, &r, dcBrush);
	r = { x + w - t, y + t, x + w, y + h - t }; ::FillRect(hdc, &r, dcBrush);
}

static inline void DualBoxColorRect(HDC hdc, HBRUSH dcBrush, COLORREF tl, COLORREF br, int x, int y, int w, int h, int t)
{
	if (w <= 0 || h <= 0 || t <= 0) return;
	int tx = (std::min)(t, w);
	int ty = (std::min)(t, h);
	RECT r;
	::SetDCBrushColor(hdc, StripPaletteFlag(tl));
	r = { x, y, x + w, y + ty };        ::FillRect(hdc, &r, dcBrush);
	r = { x, y, x + tx, y + h };        ::FillRect(hdc, &r, dcBrush);
	::SetDCBrushColor(hdc, StripPaletteFlag(br));
	r = { x, y + h - ty, x + w, y + h }; ::FillRect(hdc, &r, dcBrush);
	r = { x + w - tx, y, x + w, y + h }; ::FillRect(hdc, &r, dcBrush);
}

void CFolderView::OnDraw(CDC *pDC)
{
	pDC->SelectObject(&minifont);
	pDC->SetBkMode(TRANSPARENT);
	pDC->SetTextAlign(TA_LEFT | TA_TOP | TA_NOUPDATECP);
	pDC->SelectPalette(&m_palette, 0);
	pDC->RealizePalette();

	HBRUSH dcBrush = (HBRUSH)::GetStockObject(DC_BRUSH);
	FillColorRect(pDC->m_hDC, dcBrush, ::GetSysColor(COLOR_3DFACE), 0, 0, m_width, m_height);

	for (const auto &cur : m_layoutNodes) {
		MinimalDrawDisplayFolder(pDC, &cur, selected == &cur);
	}
}

void CFolderView::MinimalDrawDisplayFolder(CDC *pDC, const TreemapNode *cur, BOOL sel)
{
	HDC hdc = pDC->GetSafeHdc();
	HBRUSH dcBrush = (HBRUSH)::GetStockObject(DC_BRUSH);
	const COLORREF flatBg = ::GetSysColor(COLOR_3DFACE);
	const int t = m_metrics.frameThickness;
	const int b = m_metrics.border;
	const int hh = m_metrics.headerHeight;

	int x = cur->x, y = cur->y, w = cur->w + 1, h = cur->h + 1;

	if (cur->depth != -1)
		FrameColorRect(hdc, dcBrush, RGB(0, 0, 0), x, y, w, h, t);

	if (w > 2 * t && h > 2 * t) {
		COLORREF color, bright, dark;
		static_assert(_countof(FixedColors) == (CCurrentSettings::ColorCount - 2) * 3);
		int colortype = CCurrentSettings::ValidColor(cur->IsFolder()
			? theApp.m_settings.folder_color : theApp.m_settings.file_color);

		if (sel && !(cur->flags & 2))
			color = bright = dark = RGB(0, 0, 0);
		else if (cur->depth != -1) {
			if (colortype == 0) {
				color = BoxColors[cur->depth & 7];
				bright = BoxColors[(cur->depth & 7) + 8];
				dark = BoxColors[(cur->depth & 7) + 16];
			}
			else if (colortype == 1) {
				color = ::GetSysColor(COLOR_3DFACE);
				bright = ::GetSysColor(COLOR_3DHILIGHT);
				dark = ::GetSysColor(COLOR_3DSHADOW);
			}
			else {
				color = FixedColors[colortype - 2];
				bright = FixedColors[colortype - 2 + 10];
				dark = FixedColors[colortype - 2 + 20];
			}
			if (theApp.m_settings.rollover_box) {
				if (cur->flags & 4) dark = color, color = bright, bright = RGB(255, 255, 255);
				else bright = color, color = dark;
			}
		}
		else color = bright = dark = flatBg;

		DualBoxColorRect(hdc, dcBrush, bright, dark, x + t, y + t, w - 2 * t, h - 2 * t, t);
		if (cur->flags & 1) {
			const int innerT = (std::max)(t, b - 2 * t);
			FrameColorRect(hdc, dcBrush, color, x + 2 * t, y + 2 * t, w - 4 * t, h - 4 * t, innerT);
			FillColorRect(hdc, dcBrush, color, x + b, y + b, w - 2 * b, hh - b);
			if (h > hh + b && w > 2 * b) {
				FillColorRect(hdc, dcBrush, flatBg, x + b, y + hh, w - 2 * b, h - hh - b);
			}
		}
		else {
			FillColorRect(hdc, dcBrush, color, x + 2 * t, y + 2 * t, w - 4 * t, h - 4 * t);
		}
	}

	if (cur->name != NULL) {
		const RECT clipRect = { x, y, x + w, y + h };
		const int padX = m_metrics.textPadX;
		const int padY = m_metrics.textPadY;
		const int lh = m_metrics.lineHeight;

		int len = (int)wcslen(cur->name);
		CSize size;
		int tx, ty;

		HFONT nameFont = SM_SelectFontForText(hdc,
			(HFONT)minifont.GetSafeHandle(), m_unicodeFonts, cur->name, len);
		HGDIOBJ oldNameFont = ::SelectObject(hdc, nameFont);
		::GetTextExtentPoint32W(hdc, cur->name, len, &size);
		::SelectObject(hdc, oldNameFont);

		if (size.cx > w - padX || (cur->flags & 1)) tx = x + padX;
		else tx = x + (w - size.cx) / 2;
		if (size.cy > h - padX || (cur->flags & 1)) ty = y + padY;
		else ty = y + (h - size.cy) / 2;

		if ((cur->flags & TREEMAP_FLAG_SPECIAL) && !(cur->flags & TREEMAP_FLAG_UNAVAILABLE)) {
			// There's only one free-space block, so we can afford to
			// be a little less efficient with it.
			CFolderTree *ft = (CFolderTree *)GetDocument();
			if (ft != NULL) {
				CString string;
				ui64 ts = ft->totalspace;
				if (ts <= 1) ts = 1;
				si32 freepercent = (si32)PercentTenths(ft->freespace, ts);
				string.Format(CurLang->freespace_format, freepercent / 10, freepercent % 10);
				::GetTextExtentPoint32W(hdc, string.GetString(), string.GetLength(), &size);
				if (size.cx > w - padX) tx = x + padX;
				else tx = x + (w - size.cx) / 2;
				::ExtTextOutW(hdc, tx, ty - (lh * 3) / 2, ETO_CLIPPED, &clipRect, string.GetString(), (UINT)string.GetLength(), NULL);

				string = GetSizeString(ft->freespace, ft->totalspace, 0) + L" " + CurLang->free;
				::ExtTextOutW(hdc, tx, ty - lh / 2, ETO_CLIPPED, &clipRect, string.GetString(), (UINT)string.GetLength(), NULL);

				string.Format(L"%s  %llu", CurLang->files_total, ft->numfiles);
				::ExtTextOutW(hdc, tx, ty + lh / 2, ETO_CLIPPED, &clipRect, string.GetString(), (UINT)string.GetLength(), NULL);

				string.Format(L"%s  %llu", CurLang->folders_total, ft->numfolders);
				::ExtTextOutW(hdc, tx, ty + (lh * 3) / 2, ETO_CLIPPED, &clipRect, string.GetString(), (UINT)string.GetLength(), NULL);
			}
		}
		else {
			if (sel) ::SetTextColor(hdc, RGB(0xFF, 0xFF, 0xFF));
			if (cur->flags & TREEMAP_FLAG_UNAVAILABLE) {
				// The block is an estimate, so show its label and size without
				// treating it as a real file path.
				const wchar_t *label = CurLang->scan_unavailable;
				int labelLen = (int)wcslen(label);
				CSize labelSize;
				HFONT labelFont = SM_SelectFontForText(hdc,
					(HFONT)minifont.GetSafeHandle(), m_unicodeFonts, label, labelLen);
				HGDIOBJ oldLabelFont = ::SelectObject(hdc, labelFont);
				::GetTextExtentPoint32W(hdc, label, labelLen, &labelSize);
				int labelX = labelSize.cx > w - padX ? x + padX : x + (w - labelSize.cx) / 2;
				::ExtTextOutW(hdc, labelX, ty - lh / 2, ETO_CLIPPED, &clipRect, label, (UINT)labelLen, NULL);
				::SelectObject(hdc, oldLabelFont);

				CFolderTree *ft = (CFolderTree *)GetDocument();
				if (ft != NULL && cur->source != NULL && cur->index != (ui32)-1) {
					CString sizeString = GetSizeString(cur->source->sizes[cur->index], ft->totalspace, 0);
					::GetTextExtentPoint32W(hdc, sizeString.GetString(), sizeString.GetLength(), &size);
					int sizeX = size.cx > w - padX ? x + padX : x + (w - size.cx) / 2;
					::ExtTextOutW(hdc, sizeX, ty + lh / 2, ETO_CLIPPED, &clipRect, sizeString.GetString(), (UINT)sizeString.GetLength(), NULL);
				}
				if (sel) ::SetTextColor(hdc, RGB(0, 0, 0));
				return;
			}
			if (!(cur->flags & 1) && h >= m_metrics.detailMinH && w >= m_metrics.detailMinW
				&& cur->source != NULL && cur->index != (ui32)-1) {
				// Enough room (probably) for the date and file size
				CString string = FormatDiskSize(cur->source->actualsizes[cur->index]);
				CSize textSize;
				::GetTextExtentPoint32W(hdc, string.GetString(), string.GetLength(), &textSize);
				int sx = (textSize.cx > w - padX) ? x + padX : x + (w - textSize.cx) / 2;
				::ExtTextOutW(hdc, sx, ty + padY, ETO_CLIPPED, &clipRect, string.GetString(), (UINT)string.GetLength(), NULL);

				string.Empty();
				PrintDate(string, cur->source->times[cur->index]);
				::GetTextExtentPoint32W(hdc, string.GetString(), string.GetLength(), &textSize);
				int dx = (textSize.cx > w - padX) ? x + padX : x + (w - textSize.cx) / 2;
				::ExtTextOutW(hdc, dx, ty + lh, ETO_CLIPPED, &clipRect, string.GetString(), (UINT)string.GetLength(), NULL);
				ty -= lh;
			}
			oldNameFont = ::SelectObject(hdc, nameFont);
			::ExtTextOutW(hdc, tx, ty, ETO_CLIPPED, &clipRect, cur->name, (UINT)len, NULL);
			::SelectObject(hdc, oldNameFont);
			if (sel) ::SetTextColor(hdc, RGB(0, 0, 0));
		}
	}
}

BOOL CFolderView::OnEraseBkgnd(CDC* pDC)
{
	// Suppress background erasing to prevent flicker (we paint entire client area)
	return TRUE;
}

void CFolderView::OnPaint()
{
	CPaintDC dc(this);
	CRect rect;
	GetClientRect(&rect);
	int w = rect.Width();
	int h = rect.Height();
	if (w <= 0 || h <= 0) return;

	if (m_backDC.m_hDC == NULL || m_backWidth != w || m_backHeight != h) {
		ReleaseBackBuffer();
		if (m_backDC.CreateCompatibleDC(&dc) && m_backBitmap.CreateCompatibleBitmap(&dc, w, h)) {
			CBitmap *prev = m_backDC.SelectObject(&m_backBitmap);
			m_backOldBitmap = prev != NULL ? (HBITMAP)prev->GetSafeHandle() : NULL;
			m_backWidth = w;
			m_backHeight = h;
		} else {
			ReleaseBackBuffer();
			OnDraw(&dc);
			return;
		}
	}

	OnDraw(&m_backDC);
	dc.BitBlt(0, 0, w, h, &m_backDC, 0, 0, SRCCOPY);
}

void CFolderView::UpdateLiveScanLayout(AsyncScanEngine& engine, ui64 totalspace, ui64 freespace)
{
	CRect rect;
	GetClientRect(&rect);
	m_width = rect.right - rect.left;
	m_height = rect.bottom - rect.top;

	if (m_width <= 0 || m_height <= 0) return;

	m_dpi = SM_ComputeEffectiveDpi(SM_GetWindowDpi(m_hWnd), theApp.m_settings.ui_scale);
	m_metrics = TreemapEngine::GetMetrics((int)m_dpi);

	TreemapConfig config;
	config.density = theApp.m_settings.density;
	config.bias = theApp.m_settings.bias;
	config.showFreeSpace = (showfreespace != 0);
	config.dpi = (int)m_dpi;

	selected = NULL;
	lastcur = NULL;

	engine.GenerateLiveLayout(m_width - 1, m_height - 1, totalspace, freespace, config, m_layoutNodes, m_liveNameStorage);

	// OnPaint already double-buffers, so route through the normal paint path.
	InvalidateRect(NULL, FALSE);
	UpdateWindow();
}

void CFolderView::ClearLiveScanLayout(void)
{
	m_layoutNodes.clear();
	m_liveNameStorage.clear();
	selected = NULL;
	lastcur = NULL;

	if (::IsWindow(m_hWnd)) {
		InvalidateRect(NULL, FALSE);
		UpdateWindow();
	}
}

void CFolderView::SetDocument(CFreeDoc *doc)
{
	RestoreViewState(doc, {});
}

CFolderView::ViewState CFolderView::CaptureViewState() const
{
	return { rootfolder, zoomlevel, selected ? selected->source : nullptr,
		selected ? selected->index : 0 };
}

void CFolderView::RestoreViewState(CFreeDoc* doc, const ViewState& state)
{
	CFreeView::SetDocument(doc);
	rootfolder = doc ? static_cast<CFolderTree*>(doc)->GetRoot() : nullptr;
	zoomlevel = 0;
	if (rootfolder && state.root) {
		rootfolder = state.root;
		zoomlevel = state.zoom;
	}

	OnSize(0, m_width, m_height);
	// A resize during the scan can change the layout or hide the old selection.
	if (state.source) {
		for (const auto& node : m_layoutNodes) {
			if (node.source == state.source && node.index == state.index && node.name && !node.IsSpecial()) {
				selected = &node;
				UpdateTitleBar();
				break;
			}
		}
	}
	if (::IsWindow(m_hWnd)) {
		InvalidateRect(NULL, FALSE);
		UpdateWindow();
	}
}

void CFolderView::OnActivate(UINT nState, CWnd *pWndOther, BOOL bMinimized)
{
	if (nState == WA_ACTIVE || nState == WA_CLICKACTIVE)
		SetPalette();
}

void CFolderView::SetPalette(void)
{
	CDC *dc = GetDC();
	dc->SelectPalette(&m_palette, 0);
	dc->RealizePalette();
	ReleaseDC(dc);
}

void CFolderView::OnUpdate(CFreeDoc *doc)
{
	OnSize(0, m_width, m_height);

	if (::IsWindow(m_hWnd)) {
		InvalidateRect(NULL, FALSE);
		UpdateWindow();
	}

	m_infotipwnd.SetShowDelay(theApp.m_settings.infotip_delay);
	m_nametipwnd.SetShowDelay(theApp.m_settings.nametip_delay);
}

void CFolderView::OnSize(UINT nType, int cx, int cy)
{
	CRect rect;
	GetClientRect(&rect);
	m_width = cx = rect.right - rect.left;
	m_height = cy = rect.bottom - rect.top;

	ResetTips();
	m_layoutNodes.clear();
	m_liveNameStorage.clear();
	selected = NULL;
	UpdateTitleBar();

	if (rootfolder == NULL) {
		if (GetDocument() == NULL) return;
		rootfolder = ((CFolderTree *)GetDocument())->GetRoot();
		zoomlevel = 0;
		if (rootfolder == NULL) return;
	}

	m_dpi = SM_ComputeEffectiveDpi(SM_GetWindowDpi(m_hWnd), theApp.m_settings.ui_scale);
	m_metrics = TreemapEngine::GetMetrics((int)m_dpi);

	TreemapConfig config;
	config.density = theApp.m_settings.density;
	config.bias = theApp.m_settings.bias;
	config.showFreeSpace = (showfreespace != 0);
	config.dpi = (int)m_dpi;

	TreemapEngine::ComputeLayout(0, 0, cx - 1, cy - 1, rootfolder, zoomlevel, config, m_layoutNodes);
}

void CFolderView::ZoomIn(const TreemapNode *folder)
{
	CFolderTree *doc = (CFolderTree *)GetDocument();
	CFolder *oldroot = rootfolder;

	if (folder != NULL && folder->source != NULL && folder->index != (ui32)-1 && folder->source->children[folder->index] != NULL)
		rootfolder = folder->source->children[folder->index];

	if (rootfolder == oldroot) return;

	CRect start(folder->x, folder->y,
		folder->x+folder->w, folder->y+folder->h);
	CRect end;
	GetClientRect(&end);
	end.OffsetRect(-end.left, -end.top);
	if (theApp.m_settings.animated_zoom) AnimateBox(start, end);

	CFolder *parent = rootfolder->parent;
	zoomlevel = 0;
	while (parent != NULL) zoomlevel++, parent = parent->parent;
	OnUpdate(doc);
}

void CFolderView::ZoomOut(void)
{
	CFolderTree *doc = (CFolderTree *)GetDocument();
	CFolder *oldroot = rootfolder;

	if (rootfolder != NULL && rootfolder->parent != NULL)
		rootfolder = rootfolder->parent;

	if (rootfolder == oldroot) return;

	CRect start;
	GetClientRect(&start);
	start.OffsetRect(-start.left, -start.top);
	CRect end;
	end.left = end.right = start.right / 2;
	end.top = end.bottom = start.bottom / 2;
	if (theApp.m_settings.animated_zoom) AnimateBox(start, end);

	zoomlevel--;
	OnUpdate(doc);
}

void CFolderView::ZoomFull(void)
{
	CFolderTree *doc = (CFolderTree *)GetDocument();
	CFolder *oldroot = rootfolder;

	if (doc != NULL)
		rootfolder = ((CFolderTree *)doc)->GetRoot();
	else rootfolder = NULL;

	if (rootfolder == oldroot) return;

	CRect start;
	GetClientRect(&start);
	start.OffsetRect(-start.left, -start.top);
	CRect end;
	end.left = end.right = start.right / 2;
	end.top = end.bottom = start.bottom / 2;
	if (theApp.m_settings.animated_zoom) AnimateBox(start, end);

	zoomlevel = 0;
	OnUpdate(doc);
}

void CFolderView::ShowFreeSpace(BOOL shown)
{
	if (showfreespace == shown) return;
	showfreespace = shown;
	OnUpdate(GetDocument());
}

static void ComputeNewRect(CRect &result, const CRect &start, const CRect &end, ui32 max, ui32 step)
{
	if (max <= 0) max = 1;
	result.left = ((start.left * (max - step)) + (end.left * step)) / max;
	result.top = ((start.top * (max - step)) + (end.top * step)) / max;
	result.right = ((start.right * (max - step)) + (end.right * step)) / max;
	result.bottom = ((start.bottom * (max - step)) + (end.bottom * step)) / max;
}

static void MinimalRect(CDC *dc, const CRect &rect)
{
	dc->MoveTo(rect.left, rect.top);
	dc->LineTo(rect.right, rect.top);
	dc->LineTo(rect.right, rect.bottom);
	dc->LineTo(rect.left, rect.bottom);
	dc->LineTo(rect.left, rect.top);
}

void CFolderView::AnimateBox(const CRect &start, const CRect &end)
{
	// Total time of animation: 400 milliseconds + render time, or
	// about a half a second.

	ui32 step;
	CRect rect = start;
	CDC *dc = GetDC();
	dc->SetROP2(R2_NOT);
	for (step = 0; step < 8; step++) {
		ComputeNewRect(rect, start, end, 8, step);
		MinimalRect(dc, rect);
		Sleep(25);
	}
	for (step = 0; step < 8; step++) {
		ComputeNewRect(rect, start, end, 8, step);
		MinimalRect(dc, rect);
		Sleep(25);
	}
	dc->SetROP2(R2_COPYPEN);
	ReleaseDC(dc);
}

void CFolderView::OnIgnoreUpdate(CCmdUI *ui)
{
	GeneralIgnoreUpdate(ui);
}
