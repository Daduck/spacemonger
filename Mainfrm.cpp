#include "StdAfx.h"
#include "SpaceMonger.h"
#include "FolderView.h"
#include "AboutDialog.h"
#include "ScanDetailsDialog.h"
#include "DpiUtil.h"
#include "Lang.h"
#include <algorithm>
#include <cmath>
#include <vector>

/////////////////////////////////////////////////////////////////////////////
// CMainFrame

IMPLEMENT_DYNCREATE(CMainFrame, CFrameWnd)

BEGIN_MESSAGE_MAP(CMainFrame, CFrameWnd)
	//{{AFX_MSG_MAP(CMainFrame)
	ON_WM_CREATE()
	ON_WM_DESTROY()
	ON_WM_SYSCOMMAND()
	ON_WM_ERASEBKGND()
	ON_WM_ACTIVATEAPP()
	ON_WM_CLOSE()
	ON_WM_WINDOWPOSCHANGED()
	ON_WM_SHOWWINDOW()
	ON_MESSAGE(0x02E0, OnDpiChanged)
	ON_MESSAGE(WM_SCAN_NOTICE_CLICKED, OnScanNoticeClickedMessage)
	//}}AFX_MSG_MAP
	ON_UPDATE_COMMAND_UI(IDC_SCAN_NOTICE, OnScanNoticeUpdate)
	ON_UPDATE_COMMAND_UI_RANGE(100, 41000, OnIgnoreUpdate)
END_MESSAGE_MAP()

BEGIN_MESSAGE_MAP(CScanNoticeButton, CButton)
	ON_WM_LBUTTONUP()
	ON_WM_KEYUP()
END_MESSAGE_MAP()

void CScanNoticeButton::OnLButtonUp(UINT nFlags, CPoint point)
{
	CButton::OnLButtonUp(nFlags, point);
	CRect rect;
	GetClientRect(&rect);
	if (rect.PtInRect(point) && GetParent() != NULL)
		GetParent()->SendMessage(WM_SCAN_NOTICE_CLICKED, 0, 0);
}

void CScanNoticeButton::OnKeyUp(UINT nChar, UINT nRepCnt, UINT nFlags)
{
	CButton::OnKeyUp(nChar, nRepCnt, nFlags);
	if ((nChar == VK_SPACE || nChar == VK_RETURN) && GetParent() != NULL)
		GetParent()->SendMessage(WM_SCAN_NOTICE_CLICKED, 0, 0);
}

CMainFrame::CMainFrame()
	: m_dpi(96)
{
}

CMainFrame::~CMainFrame()
{
}

BOOL CMainFrame::PreCreateWindow(CREATESTRUCT& cs)
{
	CFrameWnd::PreCreateWindow(cs);

	cs.style &= ~FWS_ADDTOTITLE;
	cs.style |= WS_CLIPCHILDREN;
	cs.dwExStyle &= ~WS_EX_CLIENTEDGE;

	return(1);
}

void CMainFrame::UpdateNoticeFont(void)
{
	if (m_noticeFont.m_hObject != NULL) m_noticeFont.DeleteObject();
	UINT effectiveDpi = SM_ComputeEffectiveDpi(m_dpi, theApp.m_settings.ui_scale);
	HFONT font = SM_CreateUiFontForDpi(effectiveDpi, 9);
	if (font != NULL) {
		m_noticeFont.Attach(font);
		if (::IsWindow(m_scanNoticeButton.m_hWnd)) {
			m_scanNoticeButton.SetFont(&m_noticeFont, FALSE);
		}
	}
}

int CMainFrame::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
	if (CFrameWnd::OnCreate(lpCreateStruct) == -1) return(-1);

	SetWindowText(L"SpaceMonger");

	HINSTANCE hinst = AfxFindResourceHandle(MAKEINTRESOURCE(ID_SPACEMONGER), RT_ICON);
	HICON hicon = ::LoadIcon(hinst, MAKEINTRESOURCE(ID_SPACEMONGER));
	SetIcon(hicon, 1);

	m_dpi = SM_GetWindowDpi(m_hWnd);
	if (!m_toolbar.Create(this)) return(-1);

	if (!m_scanNoticeButton.Create(L"", WS_CHILD | WS_CLIPSIBLINGS | BS_PUSHBUTTON | WS_TABSTOP,
		CRect(0, 0, 1, 1), this, IDC_SCAN_NOTICE)) return(-1);
	m_scanNoticeButton.ShowWindow(SW_HIDE);

	WINDOWPLACEMENT w;
	w.length = sizeof(WINDOWPLACEMENT);
	::GetWindowPlacement(m_hWnd, &w);
	theApp.m_settings.rect.left = w.rcNormalPosition.left;
	theApp.m_settings.rect.top = w.rcNormalPosition.top;
	theApp.m_settings.rect.right = w.rcNormalPosition.right;
	theApp.m_settings.rect.bottom = w.rcNormalPosition.bottom;
	theApp.m_settings.showcmd = w.showCmd;

	ReloadLanguage();

	return(0);
}

void CMainFrame::OnDestroy(void)
{
	WINDOWPLACEMENT w;
	w.length = sizeof(WINDOWPLACEMENT);
	::GetWindowPlacement(m_hWnd, &w);
	theApp.m_settings.rect.left = w.rcNormalPosition.left;
	theApp.m_settings.rect.top = w.rcNormalPosition.top;
	theApp.m_settings.rect.right = w.rcNormalPosition.right;
	theApp.m_settings.rect.bottom = w.rcNormalPosition.bottom;
	theApp.m_settings.showcmd = w.showCmd;

	if (m_noticeFont.m_hObject != NULL) m_noticeFont.DeleteObject();
	CFrameWnd::OnDestroy();
}

void CMainFrame::OnActivateApp(BOOL bActive, DWORD dwThreadID)
{
	if (bActive) {
		CSpaceMonger *monger = (CSpaceMonger *)AfxGetApp();
		if (monger != NULL && monger->m_view != NULL) {
			CFolderView *view = (CFolderView *)monger->m_view;
			view->OnUpdate(monger->m_document);
		}
	}
	else {
		CSpaceMonger *monger = (CSpaceMonger *)AfxGetApp();
		if (monger != NULL && monger->m_view != NULL) {
			CFolderView *view = (CFolderView *)monger->m_view;
			view->SelectFolder(NULL);
		}
	}
}

void CMainFrame::RecalcLayout(BOOL bNotify)
{
	CRect rectBorder;
	int numwnds, wndnum, width;
	CWnd *wnd, *first, *last;

	if (m_bInRecalcLayout || !IsWindow(m_hWnd)
		|| (wnd = GetWindow(GW_CHILD)) == NULL) return;

	m_bInRecalcLayout = TRUE;

	GetClientRect(&rectBorder);
	rectBorder.OffsetRect(-rectBorder.left, -rectBorder.top);
	width = rectBorder.right - rectBorder.left;

	int barHeight = m_toolbar.GetPreferredHeight();
	if (barHeight <= 0) barHeight = SM_ScaleForDpi(28, m_dpi);

	int measuredW = 0;
	if (::IsWindow(m_scanNoticeButton.m_hWnd) && m_scanNotice.IsVisible()) {
		CString text;
		m_scanNoticeButton.GetWindowText(text);
		UINT effectiveDpi = SM_ComputeEffectiveDpi(m_dpi, theApp.m_settings.ui_scale);
		measuredW = SM_ScaleForDpi(112, effectiveDpi);
		HDC dc = ::GetDC(m_scanNoticeButton.m_hWnd);
		if (dc != NULL) {
			HGDIOBJ oldFont = m_noticeFont.m_hObject != NULL
				? ::SelectObject(dc, m_noticeFont.m_hObject) : NULL;
			SIZE sz = { 0, 0 };
			if (!text.IsEmpty()) {
				::GetTextExtentPoint32W(dc, text.GetString(), text.GetLength(), &sz);
			}
			if (oldFont != NULL) ::SelectObject(dc, oldFont);
			::ReleaseDC(m_scanNoticeButton.m_hWnd, dc);
			measuredW = (std::max)(SM_ScaleForDpi(100, effectiveDpi), (int)sz.cx + SM_ScaleForDpi(20, effectiveDpi));
		}
	}
	CRect notice = m_toolbar.FitToWidth(width, measuredW);
	m_toolbar.SetWindowPos(NULL, 0, 0, width, barHeight,
		SWP_NOZORDER | SWP_NOACTIVATE);
	if (measuredW > 0)
		m_scanNoticeButton.SetWindowPos(&CWnd::wndTop, notice.left, notice.top,
			notice.Width(), notice.Height(), SWP_NOACTIVATE | SWP_SHOWWINDOW);
	rectBorder.top = (std::min)(rectBorder.bottom, (LONG)barHeight);

	// First count how many windows need to be rearranged
	first = GetWindow(GW_CHILD);
	last = first ? first->GetWindow(GW_HWNDLAST) : NULL;
	numwnds = 0;
	if (first != NULL) {
		wnd = first;
		while (1) {
			if (wnd->m_hWnd != m_toolbar.m_hWnd && wnd->m_hWnd != m_scanNoticeButton.m_hWnd)
				numwnds++;
			if (wnd == last) break;
			wnd = wnd->GetWindow(GW_HWNDNEXT);
		}
	}

	// Now lay them all out in a horizontal band (cheap & easy)
	if (first != NULL && numwnds > 0) {
		wndnum = 0, wnd = first;
		while (1) {
			if (wnd->m_hWnd != m_toolbar.m_hWnd && wnd->m_hWnd != m_scanNoticeButton.m_hWnd) {
				wnd->SetWindowPos(NULL, rectBorder.left + (width * wndnum) / numwnds, rectBorder.top,
					(width * (wndnum+1)) / numwnds - (width * wndnum) / numwnds,
					rectBorder.bottom - rectBorder.top,
					SWP_NOZORDER);
				if (++wndnum == numwnds) break;
			}
			wnd = wnd->GetWindow(GW_HWNDNEXT);
		}
	}

	m_bInRecalcLayout = FALSE;
}

void CMainFrame::SetScanNotice(ui64 skippedDirectories, DWORD firstError,
	const std::vector<std::wstring>& paths)
{
	m_scanNotice.Set(skippedDirectories, firstError);
	m_skippedPaths = paths;

	UpdateNoticeText();
	m_scanNoticeButton.EnableWindow(TRUE);
	m_scanNoticeButton.ShowWindow(SW_SHOWNORMAL);
	RecalcLayout(0);
}

void CMainFrame::UpdateNoticeText()
{
	if (!m_scanNotice.IsVisible()) return;
	CString text;
	text.Format(CurLang->scan_partial_button_format, m_scanNotice.skippedDirectories);
	m_scanNoticeButton.SetWindowText(text);
}

void CMainFrame::ReloadLanguage()
{
	if (CMenu* menu = GetSystemMenu(FALSE)) {
		CString label = CString(L"&") + CurLang->about_spacemonger + L"...";
		if (menu->GetMenuState(ID_APP_ABOUT, MF_BYCOMMAND) == (UINT)-1) {
			menu->AppendMenu(MF_SEPARATOR);
			menu->AppendMenu(MF_STRING, ID_APP_ABOUT, label);
		} else {
			menu->ModifyMenu(ID_APP_ABOUT, MF_BYCOMMAND | MF_STRING, ID_APP_ABOUT, label);
		}
	}
	UpdateNoticeText();
	ApplyUiScale(); // Re-measure translated labels before reserving notice space.
}

void CMainFrame::ClearScanNotice(void)
{
	m_scanNotice.Clear();
	m_skippedPaths.clear();
	if (::IsWindow(m_scanNoticeButton.m_hWnd)) {
		m_scanNoticeButton.EnableWindow(FALSE);
		m_scanNoticeButton.ShowWindow(SW_HIDE);
		RecalcLayout(0);
	}
}

void CMainFrame::OnScanNoticeClicked()
{
	if (!m_scanNotice.IsVisible()) return;
	CScanDetailsDialog dialog(m_scanNotice.skippedDirectories, m_skippedPaths, this);
	dialog.DoModal();
}

LRESULT CMainFrame::OnScanNoticeClickedMessage(WPARAM wParam, LPARAM lParam)
{
	OnScanNoticeClicked();
	return 0;
}

void CMainFrame::OnScanNoticeUpdate(CCmdUI *ui)
{
	ui->Enable(m_scanNotice.IsVisible());
}

void CMainFrame::OnSysCommand(UINT nid, LPARAM lparam)
{
	if (nid == ID_APP_ABOUT) {
		CAboutDialog about;
		about.DoModal();
	}
	else CFrameWnd::OnSysCommand(nid, lparam);
}

BOOL CMainFrame::OnEraseBkgnd(CDC* pDC)
{
	return(-1);
}

void CMainFrame::OnClose()
{
	CFrameWnd::OnClose();
}

void CMainFrame::OnIgnoreUpdate(CCmdUI *ui)
{
	GeneralIgnoreUpdate(ui);
}

void CMainFrame::OnWindowPosChanged(WINDOWPOS *wp)
{
	CFrameWnd::OnWindowPosChanged(wp);

	// A move without a resize leaves the top-level tip popups at their old
	// screen positions. Rebuild them on the next hover, keeping selection.
	if (!(wp->flags & SWP_NOMOVE) && theApp.m_view && ::IsWindow(theApp.m_view->GetSafeHwnd()))
		static_cast<CFolderView*>(theApp.m_view)->ResetTips();

	WINDOWPLACEMENT w;
	w.length = sizeof(WINDOWPLACEMENT);
	::GetWindowPlacement(m_hWnd, &w);
	theApp.m_settings.rect.left = w.rcNormalPosition.left;
	theApp.m_settings.rect.top = w.rcNormalPosition.top;
	theApp.m_settings.rect.right = w.rcNormalPosition.right;
	theApp.m_settings.rect.bottom = w.rcNormalPosition.bottom;
	theApp.m_settings.showcmd = w.showCmd;
}

void CMainFrame::OnShowWindow(BOOL bShow, UINT status)
{
	CFrameWnd::OnShowWindow(bShow, status);

	WINDOWPLACEMENT w;
	w.length = sizeof(WINDOWPLACEMENT);
	::GetWindowPlacement(m_hWnd, &w);
	theApp.m_settings.rect.left = w.rcNormalPosition.left;
	theApp.m_settings.rect.top = w.rcNormalPosition.top;
	theApp.m_settings.rect.right = w.rcNormalPosition.right;
	theApp.m_settings.rect.bottom = w.rcNormalPosition.bottom;
	theApp.m_settings.showcmd = w.showCmd;
}

void CMainFrame::ApplyUiScale(void)
{
	m_dpi = SM_GetWindowDpi(m_hWnd);
	UINT effectiveDpi = SM_ComputeEffectiveDpi(m_dpi, theApp.m_settings.ui_scale);
	m_toolbar.SetDpi(effectiveDpi);
	UpdateNoticeFont();
	RecalcLayout(0);
	if (theApp.m_view != NULL && ::IsWindow(theApp.m_view->GetSafeHwnd())) {
		((CFolderView*)theApp.m_view)->OnDpiChanged(m_dpi);
	}
}

LRESULT CMainFrame::OnDpiChanged(WPARAM wParam, LPARAM lParam)
{
	UINT newDpi = HIWORD(wParam);
	if (newDpi == 0) newDpi = SM_GetWindowDpi(m_hWnd);
	m_dpi = newDpi;

	RECT* prc = (RECT*)lParam;
	if (prc != NULL) {
		SetWindowPos(NULL, prc->left, prc->top, prc->right - prc->left, prc->bottom - prc->top,
			SWP_NOZORDER | SWP_NOACTIVATE);
	}
	ApplyUiScale();
	return 0;
}

/////////////////////////////////////////////////////////////////////////////
// CMainToolBar

namespace {

HBITMAP CreatePremulDib32(int w, int h, DWORD** outBits)
{
	BITMAPINFO bmi;
	ZeroMemory(&bmi, sizeof(bmi));
	bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bmi.bmiHeader.biWidth = w;
	bmi.bmiHeader.biHeight = -h; // top-down
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;

	void* bits = NULL;
	HDC screenDC = ::GetDC(NULL);
	HBITMAP bmp = ::CreateDIBSection(screenDC, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
	if (screenDC != NULL) ::ReleaseDC(NULL, screenDC);
	if (bmp != NULL && bits != NULL) {
		memset(bits, 0, (size_t)w * (size_t)h * sizeof(DWORD));
		*outBits = static_cast<DWORD*>(bits);
	} else {
		*outBits = NULL;
	}
	return bmp;
}

inline DWORD ColorRefToBgr(COLORREF c)
{
	return ((DWORD)GetRValue(c) << 16) | ((DWORD)GetGValue(c) << 8) | (DWORD)GetBValue(c);
}

inline DWORD PremultiplyPixel(BYTE a, BYTE r, BYTE g, BYTE b)
{
	if (a == 0) return 0;
	DWORD pr = ((DWORD)r * a + 127) / 255;
	DWORD pg = ((DWORD)g * a + 127) / 255;
	DWORD pb = ((DWORD)b * a + 127) / 255;
	return ((DWORD)a << 24) | (pr << 16) | (pg << 8) | pb;
}

void DrawBevelRect(HDC dc, const RECT& r, COLORREF tlOuter, COLORREF brOuter,
	COLORREF tlInner, COLORREF brInner, int t)
{
	HBRUSH dcBrush = (HBRUSH)::GetStockObject(DC_BRUSH);
	auto fill = [&](int x, int y, int w, int h, COLORREF col) {
		if (w <= 0 || h <= 0) return;
		RECT box = { x, y, x + w, y + h };
		::SetDCBrushColor(dc, col & 0x00FFFFFF);
		::FillRect(dc, &box, dcBrush);
	};

	int rw = r.right - r.left;
	int rh = r.bottom - r.top;

	// Outer bevel
	fill(r.left, r.top, rw, t, tlOuter);
	fill(r.left, r.top, t, rh, tlOuter);
	fill(r.left, r.bottom - t, rw, t, brOuter);
	fill(r.right - t, r.top, t, rh, brOuter);

	// Inner bevel
	if (rw > 2 * t && rh > 2 * t) {
		fill(r.left + t, r.top + t, rw - 2 * t, t, tlInner);
		fill(r.left + t, r.top + t, t, rh - 2 * t, tlInner);
		fill(r.left + t, r.bottom - 2 * t, rw - 2 * t, t, brInner);
		fill(r.right - 2 * t, r.top + t, t, rh - 2 * t, brInner);
	}
}

void DrawMultilineToolbarText(HDC dc, const wchar_t* text, RECT rc, COLORREF color)
{
	::SetTextColor(dc, color);
	::DrawTextW(dc, text, -1, &rc, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX);
}

} // namespace

IMPLEMENT_DYNCREATE(CMainToolBar, CWnd)

BEGIN_MESSAGE_MAP(CMainToolBar, CWnd)
	//{{AFX_MSG_MAP(CMainToolBar)
	ON_WM_PAINT()
	ON_WM_ERASEBKGND()
	ON_WM_LBUTTONDOWN()
	ON_WM_MOUSEMOVE()
	ON_WM_LBUTTONUP()
	ON_WM_CAPTURECHANGED()
	ON_WM_CANCELMODE()
	ON_WM_SYSCOLORCHANGE()
	ON_WM_DESTROY()
	//}}AFX_MSG_MAP
END_MESSAGE_MAP()

CMainToolBar::CMainToolBar()
	: m_dpi(96)
	, m_preferredWidth(440)
	, m_preferredHeight(28)
	, m_font(NULL)
	, m_sourceIcons(NULL)
	, m_scaledIcons(NULL)
	, m_disabledIcons(NULL)
	, m_checkedBrush(NULL)
	, m_pressedIndex(-1)
	, m_pressedInside(FALSE)
{
	m_specs = SM_GetDefaultToolbarSpecs();
	for (int i = 0; i < 10; ++i) {
		m_enabled[i] = TRUE;
		m_checked[i] = FALSE;
	}
}

CMainToolBar::~CMainToolBar()
{
	DestroyGdiResources();
}

void CMainToolBar::DestroyGdiResources(void)
{
	if (m_font != NULL) { ::DeleteObject(m_font); m_font = NULL; }
	if (m_sourceIcons != NULL) { ::DeleteObject(m_sourceIcons); m_sourceIcons = NULL; }
	if (m_scaledIcons != NULL) { ::DeleteObject(m_scaledIcons); m_scaledIcons = NULL; }
	if (m_disabledIcons != NULL) { ::DeleteObject(m_disabledIcons); m_disabledIcons = NULL; }
	if (m_checkedBrush != NULL) { ::DeleteObject(m_checkedBrush); m_checkedBrush = NULL; }
}

int CMainToolBar::Create(CWnd *parent)
{
	LPCTSTR className = AfxRegisterWndClass(0, ::LoadCursor(NULL, IDC_ARROW), NULL, NULL);
	if (!CWnd::Create(className, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
		CRect(0, 0, 100, 28), parent, AFX_IDW_TOOLBAR)) {
		return 0;
	}

	HINSTANCE hinst = AfxFindResourceHandle(MAKEINTRESOURCE(IDB_TOOLBAR_ICONS), RT_BITMAP);
	m_sourceIcons = (HBITMAP)::LoadImageW(hinst, MAKEINTRESOURCEW(IDB_TOOLBAR_ICONS),
		IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION);
	if (m_sourceIcons == NULL) return 0;

	WORD ditherBits[8] = { 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA };
	HBITMAP ditherBmp = ::CreateBitmap(8, 8, 1, 1, ditherBits);
	if (ditherBmp != NULL) {
		m_checkedBrush = ::CreatePatternBrush(ditherBmp);
		::DeleteObject(ditherBmp);
	}

	m_dpi = SM_GetWindowDpi(m_hWnd);
	EnableState(ViewFree, 1);
	RebuildScaledIcons();
	RebuildLayout();

	return 1;
}

void CMainToolBar::OnDestroy()
{
	DestroyGdiResources();
	CWnd::OnDestroy();
}

void CMainToolBar::SetDpi(UINT dpi)
{
	if (dpi == 0) dpi = 96;
	m_dpi = dpi;
	RebuildScaledIcons();
	RebuildLayout();
	if (::IsWindow(m_hWnd)) {
		Invalidate(FALSE);
	}
}

void CMainToolBar::RebuildScaledIcons(void)
{
	if (m_scaledIcons != NULL) { ::DeleteObject(m_scaledIcons); m_scaledIcons = NULL; }
	if (m_disabledIcons != NULL) { ::DeleteObject(m_disabledIcons); m_disabledIcons = NULL; }
	if (m_sourceIcons == NULL) return;

	BITMAP bm = {};
	if (::GetObjectW(m_sourceIcons, sizeof(bm), &bm) != sizeof(bm) || bm.bmWidth < 160 || bm.bmHeight < 15)
		return;

	const int srcW = bm.bmWidth;
	const int srcH = bm.bmHeight;
	std::vector<DWORD> srcPixels((size_t)srcW * (size_t)srcH, 0);

	BITMAPINFO srcInfo;
	ZeroMemory(&srcInfo, sizeof(srcInfo));
	srcInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	srcInfo.bmiHeader.biWidth = srcW;
	srcInfo.bmiHeader.biHeight = -srcH;
	srcInfo.bmiHeader.biPlanes = 1;
	srcInfo.bmiHeader.biBitCount = 32;
	srcInfo.bmiHeader.biCompression = BI_RGB;

	HDC screenDC = ::GetDC(NULL);
	if (screenDC == NULL) return;
	int got = ::GetDIBits(screenDC, m_sourceIcons, 0, (UINT)srcH, srcPixels.data(), &srcInfo, DIB_RGB_COLORS);
	::ReleaseDC(NULL, screenDC);
	if (got == 0) return;

	const DWORD bgKey = srcPixels[0] & 0x00FFFFFF;
	const int srcIconW = srcW / 10;
	const int dstIconW = SM_ScaleForDpi(16, m_dpi);
	const int dstIconH = SM_ScaleForDpi(15, m_dpi);
	const int dstW = dstIconW * 10;
	const int dstH = dstIconH;

	DWORD* scaledBits = NULL;
	m_scaledIcons = CreatePremulDib32(dstW, dstH, &scaledBits);
	DWORD* disabledBits = NULL;
	m_disabledIcons = CreatePremulDib32(dstW, dstH, &disabledBits);
	if (scaledBits == NULL || disabledBits == NULL) return;

	std::vector<BYTE> fgAlpha((size_t)dstW * (size_t)dstH, 0);

	const bool isIntegerScale = (m_dpi % 96 == 0);
	const int intScale = isIntegerScale ? (int)(m_dpi / 96) : 1;

	for (int icon = 0; icon < 10; ++icon) {
		const int srcBaseX = icon * srcIconW;
		const int dstBaseX = icon * dstIconW;

		for (int dy = 0; dy < dstH; ++dy) {
			for (int dx = 0; dx < dstIconW; ++dx) {
				BYTE outA = 0, outR = 0, outG = 0, outB = 0;

				if (isIntegerScale && intScale >= 1) {
					int sx = (std::min)(srcIconW - 1, dx / intScale);
					int sy = (std::min)(srcH - 1, dy / intScale);
					DWORD px = srcPixels[(size_t)sy * (size_t)srcW + (size_t)(srcBaseX + sx)];
					if ((px & 0x00FFFFFF) != bgKey) {
						outA = 255;
						outR = (BYTE)((px >> 16) & 0xFF);
						outG = (BYTE)((px >> 8) & 0xFF);
						outB = (BYTE)(px & 0xFF);
					}
				} else {
					// Box-filter within each icon cell over premultiplied source pixels
					// so transparent background never bleeds into icon edges.
					float fx0 = (float)dx * (float)srcIconW / (float)dstIconW;
					float fx1 = (float)(dx + 1) * (float)srcIconW / (float)dstIconW;
					float fy0 = (float)dy * (float)srcH / (float)dstH;
					float fy1 = (float)(dy + 1) * (float)srcH / (float)dstH;

					int sx0 = (std::max)(0, (int)std::floor(fx0));
					int sx1 = (std::min)(srcIconW - 1, (int)std::floor(fx1 - 1e-4f));
					int sy0 = (std::max)(0, (int)std::floor(fy0));
					int sy1 = (std::min)(srcH - 1, (int)std::floor(fy1 - 1e-4f));

					float sumArea = 0.0f, sumA = 0.0f, sumR = 0.0f, sumG = 0.0f, sumB = 0.0f;
					for (int sy = sy0; sy <= sy1; ++sy) {
						float wy = (std::min)((float)(sy + 1), fy1) - (std::max)((float)sy, fy0);
						if (wy <= 0.0f) continue;
						for (int sx = sx0; sx <= sx1; ++sx) {
							float wx = (std::min)((float)(sx + 1), fx1) - (std::max)((float)sx, fx0);
							if (wx <= 0.0f) continue;
							float w = wx * wy;
							sumArea += w;
							DWORD px = srcPixels[(size_t)sy * (size_t)srcW + (size_t)(srcBaseX + sx)];
							if ((px & 0x00FFFFFF) != bgKey) {
								sumA += w * 255.0f;
								sumR += w * (float)((px >> 16) & 0xFF);
								sumG += w * (float)((px >> 8) & 0xFF);
								sumB += w * (float)(px & 0xFF);
							}
						}
					}

					if (sumArea > 0.0f) {
						outA = (BYTE)(std::min)(255, (int)std::lround(sumA / sumArea));
						if (outA > 0) {
							outR = (BYTE)(std::min)(255, (int)std::lround(sumR / sumArea));
							outG = (BYTE)(std::min)(255, (int)std::lround(sumG / sumArea));
							outB = (BYTE)(std::min)(255, (int)std::lround(sumB / sumArea));
						}
					}
				}

				const size_t idx = (size_t)dy * (size_t)dstW + (size_t)(dstBaseX + dx);
				if (isIntegerScale) {
					scaledBits[idx] = PremultiplyPixel(outA, outR, outG, outB);
				} else {
					// sumR/G/B divided by sumArea are already premultiplied RGB components
					scaledBits[idx] = ((DWORD)outA << 24) | ((DWORD)outR << 16) | ((DWORD)outG << 8) | (DWORD)outB;
				}
				fgAlpha[idx] = outA;
			}
		}
	}

	// Build classic Win95 embossed disabled icon strip:
	// 3DHILIGHT shifted (+t, +t) beneath 3DSHADOW at (0, 0).
	const COLORREF shadowCol = ::GetSysColor(COLOR_3DSHADOW);
	const COLORREF hilightCol = ::GetSysColor(COLOR_3DHILIGHT);
	const BYTE sr = GetRValue(shadowCol), sg = GetGValue(shadowCol), sb = GetBValue(shadowCol);
	const BYTE hr = GetRValue(hilightCol), hg = GetGValue(hilightCol), hb = GetBValue(hilightCol);
	const int t = SM_ScaleMin1(1, m_dpi);

	for (int icon = 0; icon < 10; ++icon) {
		const int dstBaseX = icon * dstIconW;
		for (int dy = 0; dy < dstH; ++dy) {
			for (int dx = 0; dx < dstIconW; ++dx) {
				const size_t idx = (size_t)dy * (size_t)dstW + (size_t)(dstBaseX + dx);
				BYTE aShadow = fgAlpha[idx];
				if (aShadow >= 96) {
					disabledBits[idx] = PremultiplyPixel(aShadow, sr, sg, sb);
				} else if (dx >= t && dy >= t) {
					BYTE aHi = fgAlpha[(size_t)(dy - t) * (size_t)dstW + (size_t)(dstBaseX + dx - t)];
					if (aHi >= 96) {
						disabledBits[idx] = PremultiplyPixel(aHi, hr, hg, hb);
					}
				}
			}
		}
	}
}

void CMainToolBar::RebuildLayout(void)
{
	if (m_font != NULL) { ::DeleteObject(m_font); m_font = NULL; }

	// Match the compact proportions of the original toolbar at each DPI.
	const int fontHeight = -SM_ScaleForDpi(9, m_dpi);
	m_font = ::CreateFontW(fontHeight, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
		DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
		DEFAULT_PITCH | FF_SWISS, L"Tahoma");

	std::vector<SIZE> textSizes(10, SIZE{ 0, 0 });
	HDC dc = ::GetDC(NULL);
	if (dc != NULL) {
		HGDIOBJ old = m_font != NULL ? ::SelectObject(dc, m_font) : NULL;
		for (int i = 0; i < 10; ++i) {
			const wchar_t* label = CurLang->toolbar_labels[i];
			if (label != NULL) {
				RECT rc = { 0, 0, 0, 0 };
				::DrawTextW(dc, label, -1, &rc, DT_SINGLELINE | DT_CALCRECT | DT_NOPREFIX);
				textSizes[(size_t)i].cx = rc.right - rc.left;
				textSizes[(size_t)i].cy = rc.bottom - rc.top;
			}
		}
		if (old != NULL) ::SelectObject(dc, old);
		::ReleaseDC(NULL, dc);
	}

	ComputeToolbarLayout(m_specs, textSizes, m_dpi, m_fullLayout, m_preferredWidth, m_preferredHeight);
}

void CMainToolBar::EnableState(int state, BOOL enabled)
{
	switch (state) {
	case CMainToolBar::ViewFree:
		if (m_checked[5] != (enabled != 0)) {
			m_checked[5] = (enabled != 0);
			if (::IsWindow(m_hWnd)) Invalidate(FALSE);
		}
		break;
	default:
		break;
	}
}

void CMainToolBar::SetButtonEnabledIfChanged(int iconIndex, BOOL enable)
{
	BOOL norm = (enable != 0);
	if (m_enabled[iconIndex] != norm) {
		m_enabled[iconIndex] = norm;
		if (::IsWindow(m_hWnd)) {
			for (const auto& it : m_layout) {
				if (it.kind == ToolbarItemKind::Button && it.iconIndex == iconIndex) {
					InvalidateRect(&it.bounds, FALSE);
					break;
				}
			}
		}
	}
}

void CMainToolBar::UpdateButtonsForView(CFolderView *view)
{
	CSpaceMonger *app = (CSpaceMonger *)AfxGetApp();
	SetButtonEnabledIfChanged(6, view->IsAnythingOpen() && view->IsAnythingSelected());
	SetButtonEnabledIfChanged(7, !app->m_settings.disable_delete
		&& view->IsAnythingOpen() && view->IsAnythingSelected());
	SetButtonEnabledIfChanged(0, 1);
	SetButtonEnabledIfChanged(1, view->IsAnythingOpen());
	SetButtonEnabledIfChanged(2, view->IsAnythingOpen() && !view->IsZoomFull());
	SetButtonEnabledIfChanged(4, view->IsAnythingOpen() && !view->IsZoomFull());
	SetButtonEnabledIfChanged(3, view->IsAnythingOpen() && view->IsAnythingSelected()
		&& view->IsSelectedAFolder());
	SetButtonEnabledIfChanged(5, view->IsAnythingOpen());
	SetButtonEnabledIfChanged(8, 1);
	SetButtonEnabledIfChanged(9, 1);
}

RECT CMainToolBar::FitToWidth(int width, int noticeWidth)
{
	// A pressed button can disappear or become the overflow button on resize.
	if (m_pressedIndex >= 0) OnCancelMode();
	const size_t previousCount = m_layout.size();
	const bool hadOverflow = !m_layout.empty() && m_layout.back().kind == ToolbarItemKind::Overflow;
	RECT notice = FitToolbarLayout(m_fullLayout, m_dpi, width, noticeWidth, m_layout);
	const bool overflow = !m_layout.empty() && m_layout.back().kind == ToolbarItemKind::Overflow;
	if (previousCount != m_layout.size() || hadOverflow || overflow) Invalidate(FALSE);
	return notice;
}

void CMainToolBar::ShowOverflowMenu(size_t first, CPoint point)
{
	CMenu menu;
	if (!menu.CreatePopupMenu()) return;
	FillToolbarOverflowMenu(menu.GetSafeHmenu(), m_specs, first, CurLang->toolbar_labels, m_enabled, m_checked);
	ClientToScreen(&point);
	UINT command = ::TrackPopupMenuEx(menu.GetSafeHmenu(),
		TPM_RETURNCMD | TPM_NONOTIFY | TPM_LEFTALIGN | TPM_LEFTBUTTON, point.x, point.y, m_hWnd, NULL);
	if (command && GetParent())
		GetParent()->PostMessage(WM_COMMAND, MAKEWPARAM(command, 0), (LPARAM)m_hWnd);
}

int CMainToolBar::HitTestButton(CPoint point) const
{
	return HitTestToolbarItem(m_layout, point.x, point.y);
}

BOOL CMainToolBar::OnEraseBkgnd(CDC *pDC)
{
	return TRUE;
}

void CMainToolBar::OnPaint()
{
	CPaintDC dc(this);
	CRect client;
	GetClientRect(&client);
	int cw = client.Width();
	int ch = client.Height();
	if (cw <= 0 || ch <= 0) return;

	CDC memDC;
	memDC.CreateCompatibleDC(&dc);
	CBitmap backBmp;
	backBmp.CreateCompatibleBitmap(&dc, cw, ch);
	CBitmap* oldBack = memDC.SelectObject(&backBmp);

	const COLORREF face = ::GetSysColor(COLOR_3DFACE);
	const COLORREF hilight = ::GetSysColor(COLOR_3DHILIGHT);
	const COLORREF shadow = ::GetSysColor(COLOR_3DSHADOW);
	const COLORREF dkshadow = ::GetSysColor(COLOR_3DDKSHADOW);
	const COLORREF btnText = ::GetSysColor(COLOR_BTNTEXT);

	HBRUSH dcBrush = (HBRUSH)::GetStockObject(DC_BRUSH);
	::SetDCBrushColor(memDC.m_hDC, face);
	::FillRect(memDC.m_hDC, &client, dcBrush);

	const int t = SM_ScaleMin1(1, m_dpi);
	RECT bottomRule = { 0, ch - t, cw, ch };
	::SetDCBrushColor(memDC.m_hDC, shadow);
	::FillRect(memDC.m_hDC, &bottomRule, dcBrush);

	CDC iconDC;
	iconDC.CreateCompatibleDC(&memDC);
	HGDIOBJ oldIconBmp = NULL;
	const int iconW = SM_ScaleForDpi(16, m_dpi);
	const int iconH = SM_ScaleForDpi(15, m_dpi);

	HGDIOBJ oldFont = m_font != NULL ? ::SelectObject(memDC.m_hDC, m_font) : NULL;
	::SetBkMode(memDC.m_hDC, TRANSPARENT);

	BLENDFUNCTION bf = {};
	bf.BlendOp = AC_SRC_OVER;
	bf.SourceConstantAlpha = 255;
	bf.AlphaFormat = AC_SRC_ALPHA;

	for (size_t i = 0; i < m_layout.size(); ++i) {
		const ToolbarItemLayout& it = m_layout[i];
		if (it.kind == ToolbarItemKind::Separator) {
			int midX = (it.bounds.left + it.bounds.right) / 2;
			RECT leftLine = { midX - t, it.bounds.top, midX, it.bounds.bottom };
			RECT rightLine = { midX, it.bounds.top, midX + t, it.bounds.bottom };
			::SetDCBrushColor(memDC.m_hDC, shadow);
			::FillRect(memDC.m_hDC, &leftLine, dcBrush);
			::SetDCBrushColor(memDC.m_hDC, hilight);
			::FillRect(memDC.m_hDC, &rightLine, dcBrush);
			continue;
		}

		const int idx = it.iconIndex;
		const BOOL enabled = (idx >= 0 && idx < 10) ? m_enabled[idx] : TRUE;
		const BOOL checked = (idx >= 0 && idx < 10) ? m_checked[idx] : FALSE;
		const BOOL pressed = enabled && (m_pressedIndex == (int)i && m_pressedInside);
		const BOOL sunken = (pressed || (enabled && checked));

		if (checked && enabled && !pressed && m_checkedBrush != NULL) {
			RECT inner = { it.bounds.left + 2 * t, it.bounds.top + 2 * t,
				it.bounds.right - 2 * t, it.bounds.bottom - 2 * t };
			::SetTextColor(memDC.m_hDC, hilight);
			::SetBkColor(memDC.m_hDC, face);
			::FillRect(memDC.m_hDC, &inner, m_checkedBrush);
			::SetBkMode(memDC.m_hDC, TRANSPARENT);
		}

		if (sunken) {
			DrawBevelRect(memDC.m_hDC, it.bounds, dkshadow, hilight, shadow, face, t);
		} else {
			DrawBevelRect(memDC.m_hDC, it.bounds, hilight, dkshadow, face, shadow, t);
		}

		const int shift = sunken ? t : 0;
		if (it.kind == ToolbarItemKind::Overflow) {
			RECT label = it.bounds;
			::OffsetRect(&label, shift, shift);
			DrawMultilineToolbarText(memDC.m_hDC, L"\u00bb", label, btnText);
			continue;
		}

		HBITMAP strip = enabled ? m_scaledIcons : m_disabledIcons;
		if (strip != NULL && idx >= 0 && idx < 10) {
			HGDIOBJ prev = ::SelectObject(iconDC.m_hDC, strip);
			if (oldIconBmp == NULL) oldIconBmp = prev;
			::AlphaBlend(memDC.m_hDC,
				it.iconRect.left + shift, it.iconRect.top + shift, iconW, iconH,
				iconDC.m_hDC, idx * iconW, 0, iconW, iconH, bf);
		}

		if (idx >= 0 && idx < 10 && CurLang->toolbar_labels[idx] != NULL) {
			RECT tr = it.textRect;
			::OffsetRect(&tr, shift, shift);
			if (enabled) {
				DrawMultilineToolbarText(memDC.m_hDC, CurLang->toolbar_labels[idx], tr, btnText);
			} else {
				RECT hiTr = tr;
				::OffsetRect(&hiTr, t, t);
				DrawMultilineToolbarText(memDC.m_hDC, CurLang->toolbar_labels[idx], hiTr, hilight);
				DrawMultilineToolbarText(memDC.m_hDC, CurLang->toolbar_labels[idx], tr, shadow);
			}
		}
	}

	if (oldIconBmp != NULL) ::SelectObject(iconDC.m_hDC, oldIconBmp);
	if (oldFont != NULL) ::SelectObject(memDC.m_hDC, oldFont);

	dc.BitBlt(0, 0, cw, ch, &memDC, 0, 0, SRCCOPY);
	memDC.SelectObject(oldBack);
}

void CMainToolBar::OnLButtonDown(UINT nFlags, CPoint point)
{
	int hit = HitTestButton(point);
	if (hit >= 0) {
		int iconIdx = m_layout[(size_t)hit].iconIndex;
		if (m_layout[(size_t)hit].kind == ToolbarItemKind::Overflow ||
			(iconIdx >= 0 && iconIdx < 10 && m_enabled[iconIdx])) {
			m_pressedIndex = hit;
			m_pressedInside = TRUE;
			SetCapture();
			InvalidateRect(&m_layout[(size_t)hit].bounds, FALSE);
			UpdateWindow();
			return;
		}
	}
	CWnd::OnLButtonDown(nFlags, point);
}

void CMainToolBar::OnMouseMove(UINT nFlags, CPoint point)
{
	if (m_pressedIndex >= 0) {
		int hit = HitTestButton(point);
		BOOL inside = (hit == m_pressedIndex);
		if (inside != m_pressedInside) {
			m_pressedInside = inside;
			InvalidateRect(&m_layout[(size_t)m_pressedIndex].bounds, FALSE);
			UpdateWindow();
		}
	}
	CWnd::OnMouseMove(nFlags, point);
}

void CMainToolBar::OnLButtonUp(UINT nFlags, CPoint point)
{
	if (m_pressedIndex >= 0) {
		int idx = m_pressedIndex;
		int hit = HitTestButton(point);
		BOOL fire = (hit == idx);
		UINT cmdId = m_layout[(size_t)idx].commandId;
		int iconIdx = m_layout[(size_t)idx].iconIndex;
		const bool overflow = m_layout[(size_t)idx].kind == ToolbarItemKind::Overflow;
		RECT invalidRect = m_layout[(size_t)idx].bounds;

		m_pressedIndex = -1;
		m_pressedInside = FALSE;
		if (GetCapture() == this) ReleaseCapture();

		InvalidateRect(&invalidRect, FALSE);
		UpdateWindow();

		if (fire && overflow) {
			ShowOverflowMenu((size_t)idx, CPoint(invalidRect.left, invalidRect.bottom));
		} else if (fire && iconIdx >= 0 && iconIdx < 10 && m_enabled[iconIdx] && GetParent() != NULL) {
			GetParent()->PostMessage(WM_COMMAND, MAKEWPARAM(cmdId, 0), (LPARAM)m_hWnd);
		}
		return;
	}
	CWnd::OnLButtonUp(nFlags, point);
}

void CMainToolBar::OnCaptureChanged(CWnd *pWnd)
{
	if (m_pressedIndex >= 0 && pWnd != this) {
		RECT invalidRect = m_layout[(size_t)m_pressedIndex].bounds;
		m_pressedIndex = -1;
		m_pressedInside = FALSE;
		InvalidateRect(&invalidRect, FALSE);
	}
	CWnd::OnCaptureChanged(pWnd);
}

void CMainToolBar::OnCancelMode()
{
	if (m_pressedIndex >= 0) {
		RECT invalidRect = m_layout[(size_t)m_pressedIndex].bounds;
		m_pressedIndex = -1;
		m_pressedInside = FALSE;
		if (GetCapture() == this) ReleaseCapture();
		InvalidateRect(&invalidRect, FALSE);
	}
	CWnd::OnCancelMode();
}

void CMainToolBar::OnSysColorChange()
{
	CWnd::OnSysColorChange();
	RebuildScaledIcons();
	Invalidate(FALSE);
}
