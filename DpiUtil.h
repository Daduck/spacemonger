#ifndef DPI_UTIL_H
#define DPI_UTIL_H

#include <windows.h>

inline UINT SM_GetWindowDpi(HWND hwnd)
{
	typedef UINT (WINAPI *GetDpiForWindowProc)(HWND);
	static const GetDpiForWindowProc pGetDpiForWindow = []() {
		HMODULE hUser32 = ::GetModuleHandleW(L"user32.dll");
		return hUser32 == NULL ? nullptr
			: reinterpret_cast<GetDpiForWindowProc>(::GetProcAddress(hUser32, "GetDpiForWindow"));
	}();

	if (pGetDpiForWindow != nullptr && hwnd != NULL) {
		UINT dpi = pGetDpiForWindow(hwnd);
		if (dpi != 0) return dpi;
	}

	HDC hdc = ::GetDC(hwnd);
	UINT dpi = 96;
	if (hdc != NULL) {
		int cap = ::GetDeviceCaps(hdc, LOGPIXELSY);
		if (cap > 0) dpi = (UINT)cap;
		::ReleaseDC(hwnd, hdc);
	}
	return dpi != 0 ? dpi : 96;
}

inline int SM_ScaleForDpi(int px96, UINT dpi)
{
	if (dpi == 0) dpi = 96;
	return ::MulDiv(px96, (int)dpi, 96);
}

inline int SM_ScaleMin1(int px96, UINT dpi)
{
	int v = SM_ScaleForDpi(px96, dpi);
	return v < 1 ? 1 : v;
}

inline int SM_NormalizeUiScale(int uiScale)
{
	if (uiScale == 0 || uiScale == 100 || uiScale == 110 || uiScale == 125 || uiScale == 150 || uiScale == 175)
		return uiScale;
	return 0;
}

inline UINT SM_ComputeEffectiveDpi(UINT monitorDpi, int uiScale)
{
	if (monitorDpi == 0) monitorDpi = 96;
	int normalized = SM_NormalizeUiScale(uiScale);
	int pct = (normalized == 0) ? 100 : normalized;
	int eff = ::MulDiv((int)monitorDpi, pct, 100);
	if (eff < 96) eff = 96;
	if (eff > 384) eff = 384;
	return (UINT)eff;
}

inline RECT SM_GetMonitorWorkAreaForPoint(POINT pt)
{
	HMONITOR mon = ::MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
	if (mon != NULL) {
		MONITORINFO mi;
		mi.cbSize = sizeof(mi);
		if (::GetMonitorInfoW(mon, &mi)) {
			return mi.rcWork;
		}
	}
	RECT fallback = { 0, 0, ::GetSystemMetrics(SM_CXSCREEN), ::GetSystemMetrics(SM_CYSCREEN) };
	return fallback;
}

inline RECT SM_GetMonitorWorkAreaForRect(const RECT& rc)
{
	HMONITOR mon = ::MonitorFromRect(&rc, MONITOR_DEFAULTTONEAREST);
	if (mon != NULL) {
		MONITORINFO mi;
		mi.cbSize = sizeof(mi);
		if (::GetMonitorInfoW(mon, &mi)) {
			return mi.rcWork;
		}
	}
	RECT fallback = { 0, 0, ::GetSystemMetrics(SM_CXSCREEN), ::GetSystemMetrics(SM_CYSCREEN) };
	return fallback;
}

inline RECT SM_ClampRectToWorkArea(RECT rect, const RECT& workArea, int minVisiblePx = 8)
{
	if (rect.top > rect.bottom) {
		LONG temp = rect.top;
		rect.top = rect.bottom;
		rect.bottom = temp;
	}
	if (rect.left > rect.right) {
		LONG temp = rect.left;
		rect.left = rect.right;
		rect.right = temp;
	}

	LONG workW = workArea.right - workArea.left;
	LONG workH = workArea.bottom - workArea.top;
	if (workW <= 0 || workH <= 0) return rect;

	if (minVisiblePx < 1) minVisiblePx = 1;
	if (minVisiblePx > workW) minVisiblePx = (int)workW;
	if (minVisiblePx > workH) minVisiblePx = (int)workH;

	if (rect.right - rect.left > workW) rect.right = rect.left + workW;
	if (rect.bottom - rect.top > workH) rect.bottom = rect.top + workH;

	if (rect.top > workArea.bottom - minVisiblePx) {
		LONG delta = rect.top - (workArea.bottom - minVisiblePx);
		rect.top -= delta;
		rect.bottom -= delta;
	}
	if (rect.left > workArea.right - minVisiblePx) {
		LONG delta = rect.left - (workArea.right - minVisiblePx);
		rect.left -= delta;
		rect.right -= delta;
	}
	if (rect.right < workArea.left + minVisiblePx) {
		LONG delta = (workArea.left + minVisiblePx) - rect.right;
		rect.left += delta;
		rect.right += delta;
	}
	if (rect.bottom < workArea.top + minVisiblePx) {
		LONG delta = (workArea.top + minVisiblePx) - rect.bottom;
		rect.top += delta;
		rect.bottom += delta;
	}

	return rect;
}

inline HFONT SM_CreateUiFontForDpi(UINT dpi, int pointSize = 9, int weight = FW_NORMAL, const wchar_t* faceOverride = NULL)
{
	if (dpi == 0) dpi = 96;

	if (faceOverride == NULL) {
		typedef BOOL (WINAPI *SystemParametersInfoForDpiProc)(UINT, UINT, PVOID, UINT, UINT);
		static const SystemParametersInfoForDpiProc pSpiForDpi = []() {
			HMODULE hUser32 = ::GetModuleHandleW(L"user32.dll");
			return hUser32 == NULL ? nullptr
				: reinterpret_cast<SystemParametersInfoForDpiProc>(
					::GetProcAddress(hUser32, "SystemParametersInfoForDpi"));
		}();

		if (pSpiForDpi != nullptr) {
			NONCLIENTMETRICSW ncm;
			ZeroMemory(&ncm, sizeof(ncm));
			ncm.cbSize = sizeof(ncm);
			if (pSpiForDpi(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0, dpi)) {
				if (pointSize > 0) ncm.lfMessageFont.lfHeight = -::MulDiv(pointSize, (int)dpi, 72);
				if (weight != FW_NORMAL) ncm.lfMessageFont.lfWeight = weight;
				ncm.lfMessageFont.lfQuality = CLEARTYPE_QUALITY;
				HFONT f = ::CreateFontIndirectW(&ncm.lfMessageFont);
				if (f != NULL) return f;
			}
		}
	}

	int height = -::MulDiv(pointSize > 0 ? pointSize : 9, (int)dpi, 72);
	const wchar_t* face = faceOverride != NULL ? faceOverride : L"Segoe UI";
	return ::CreateFontW(height, 0, 0, 0, weight, FALSE, FALSE, FALSE,
		DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
		CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, face);
}

#endif // DPI_UTIL_H
