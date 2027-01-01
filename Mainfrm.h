#ifndef CMAINFRAME_H
#define CMAINFRAME_H

#ifdef bool
#pragma push_macro("bool")
#undef bool
#endif
#include <string>
#include <vector>
#ifdef bool
#pragma pop_macro("bool")
#endif
#include "ScanNotice.h"
#include "ToolbarLayout.h"

#define WM_SCAN_NOTICE_CLICKED (WM_APP + 42)

class CScanNoticeButton : public CButton {
protected:
	afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
	afx_msg void OnKeyUp(UINT nChar, UINT nRepCnt, UINT nFlags);
	DECLARE_MESSAGE_MAP()
};

class CMainToolBar : public CWnd {
public:
	CMainToolBar();
	virtual ~CMainToolBar();
	DECLARE_DYNCREATE(CMainToolBar)

	virtual int Create(CWnd *parent);

	enum {
		NoState = 0,
		ViewFree,
	};

	virtual void EnableState(int state, BOOL enabled);
	void UpdateButtonsForView(class CFolderView *view);

	RECT FitToWidth(int width, int noticeWidth);
	void SetDpi(UINT dpi);
	int GetPreferredHeight(void) const { return m_preferredHeight; }
	int GetPreferredWidth(void) const { return m_preferredWidth; }

protected:
	void RebuildLayout(void);
	void ShowOverflowMenu(size_t first, CPoint point);
	void RebuildScaledIcons(void);
	void DestroyGdiResources(void);
	void SetButtonEnabledIfChanged(int iconIndex, BOOL enable);
	int HitTestButton(CPoint point) const;

	//{{AFX_MSG(CMainToolBar)
	afx_msg void OnPaint();
	afx_msg BOOL OnEraseBkgnd(CDC *pDC);
	afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
	afx_msg void OnMouseMove(UINT nFlags, CPoint point);
	afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
	afx_msg void OnCaptureChanged(CWnd *pWnd);
	afx_msg void OnCancelMode();
	afx_msg void OnSysColorChange();
	afx_msg void OnDestroy();
	//}}AFX_MSG
	DECLARE_MESSAGE_MAP()

protected:
	UINT m_dpi;
	int m_preferredWidth;
	int m_preferredHeight;
	HFONT m_font;
	HBITMAP m_sourceIcons;
	HBITMAP m_scaledIcons;
	HBITMAP m_disabledIcons;
	HBRUSH m_checkedBrush;
	std::vector<ToolbarItemSpec> m_specs;
	std::vector<ToolbarItemLayout> m_fullLayout;
	std::vector<ToolbarItemLayout> m_layout;
	BOOL m_enabled[10];
	BOOL m_checked[10];
	int m_pressedIndex;
	BOOL m_pressedInside;
};

class CMainFrame : public CFrameWnd {
public:
	CMainFrame();
	virtual ~CMainFrame();
	DECLARE_DYNCREATE(CMainFrame)
	BOOL PreCreateWindow(CREATESTRUCT& cs);

	virtual void RecalcLayout(BOOL bNotify);
	void ApplyUiScale(void);
	void ReloadLanguage(void);
	void SetScanNotice(ui64 skippedDirectories, DWORD firstError,
		const std::vector<std::wstring>& paths);
	void ClearScanNotice(void);

protected:
	void UpdateNoticeFont(void);
	void UpdateNoticeText(void);

	//{{AFX_MSG(CMainFrame)
	afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
	afx_msg void OnDestroy(void);
	afx_msg void OnSysCommand(UINT nid, LPARAM lparam);
	afx_msg void OnClose();
	afx_msg void OnActivateApp(BOOL bActive, DWORD dwThreadID);
	afx_msg BOOL OnEraseBkgnd(CDC* pDC);
	afx_msg void OnWindowPosChanged(WINDOWPOS *wp);
	afx_msg void OnShowWindow(BOOL bShow, UINT status);
	afx_msg LRESULT OnDpiChanged(WPARAM wParam, LPARAM lParam);
	afx_msg void OnScanNoticeClicked();
	afx_msg LRESULT OnScanNoticeClickedMessage(WPARAM wParam, LPARAM lParam);
	afx_msg void OnScanNoticeUpdate(CCmdUI *ui);
	//}}AFX_MSG
	afx_msg void OnIgnoreUpdate(CCmdUI *ui);
	DECLARE_MESSAGE_MAP()

public:
	CMainToolBar m_toolbar;

protected:
	UINT m_dpi;
	CFont m_noticeFont;
	CScanNoticeButton m_scanNoticeButton;
	ScanNoticeState m_scanNotice;
	std::vector<std::wstring> m_skippedPaths;
};

#endif
