#include "stdafx.h"
#include "spacemonger.h"
#include "FolderTree.h"
#include "FolderView.h"
#include "MainFrm.h"
#include "AsyncScanEngine.h"
#include "PathUtil.h"
#include "ScanAccounting.h"
#include "Lang.h"
#include "DpiUtil.h"
#include <algorithm>
#include <cmath>

CFolderTree::CFolderTree()
{
	root = cur = NULL;
	freespace = usedspace = totalspace = 0;
	m_path = "";
}

CFolderTree::~CFolderTree()
{
	if (root != NULL) delete root;
}

BOOL CFolderTree::LoadTree(const CString &path, BOOL includespace, CWnd *modalwin)
{
	CFolderDialog dialog;

	if (path == "") return 1;

	CMainFrame *frame = (CMainFrame *)theApp.m_mainframe;
	if (frame != NULL && ::IsWindow(frame->m_hWnd)) frame->ClearScanNotice();

	dialog.Create(IDD_SCAN_DIALOG, modalwin);
	dialog.Reset();

	m_path = path;
	GetSpace(path);
	if (root != NULL) { delete root; root = NULL; }
	nameArena.Reset();
	cur = NULL;
	filespace = 0;

	std::wstring widePath(path.GetString());
	std::wstring absPath = PathUtil::GetAbsolutePath(widePath);
	absPath = PathUtil::EnsureTrailingBackslash(absPath);
	wchar_t volumePath[MAX_PATH] = { 0 };
	bool isVolumeRoot = GetVolumePathNameW(absPath.c_str(), volumePath, _countof(volumePath))
		&& _wcsicmp(absPath.c_str(), volumePath) == 0;
	std::wstring preparedPath = PathUtil::PrepareLongPath(absPath);
	preparedPath = PathUtil::EnsureTrailingBackslash(preparedPath);
	BOOL aligned = (clustersize != 0 && (clustersize & (clustersize - 1)) == 0);

	AsyncScanEngine engine;
	if (!engine.StartScan(preparedPath, clustersize - 1, aligned)) {
		dialog.DestroyWindow();
		return 0;
	}

	// Pumps pending messages; returns 0 if WM_QUIT arrived (scan is torn down).
	auto pumpMessages = [&]() -> BOOL {
		MSG msg;
		while (::PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
			if (msg.message == WM_QUIT) {
				engine.Cancel();
				engine.WaitForCompletion();
				dialog.DestroyWindow();
				::PostQuitMessage((int)msg.wParam);
				return 0;
			}
			::TranslateMessage(&msg);
			::DispatchMessage(&msg);
		}
		return 1;
	};

	DWORD last_ui_tick = 0;
	DWORD last_render_tick = 0;
	ui64 last_render_bytes = (ui64)-1;
	ui64 last_render_entries = (ui64)-1;
	while (engine.IsScanning()) {
		if (!pumpMessages()) return 0;

		if (dialog.cancelled) {
			engine.Cancel();
			break;
		}

		DWORD now = ::GetTickCount();
		if (now - last_ui_tick >= 50) {
			last_ui_tick = now;
			dialog.UpdateFromProgress(engine.GetProgress(), usedspace);
		}

		if (now - last_render_tick >= 250) {
			last_render_tick = now;
			CFolderView *fv = (CFolderView *)theApp.m_view;
			if (fv != NULL && ::IsWindow(fv->m_hWnd)) {
				// Re-walking and re-laying-out the tree stalls the workers
				// (it holds the tree lock), so skip it when nothing changed.
				ScanProgress progress = engine.GetProgress();
				ui64 entries = progress.numFiles + progress.numFolders;
				if (progress.bytesScanned != last_render_bytes || entries != last_render_entries) {
					last_render_bytes = progress.bytesScanned;
					last_render_entries = entries;
					fv->UpdateLiveScanLayout(engine, totalspace, freespace);
				}
			}
		}

		::Sleep(15);
	}

	// Keep pumping while the workers wind down so the UI stays responsive even
	// if one of them is stuck in a slow filesystem call.
	engine.RequestStop();
	while (!engine.IsFinished()) {
		if (!pumpMessages()) return 0;
		if (dialog.cancelled) engine.Cancel();
		::Sleep(10);
	}

	engine.WaitForCompletion();
	ScanProgress resultProgress = engine.GetProgress();

	if (dialog.cancelled || engine.IsCancelled() || resultProgress.isFailed) {
		// The view may still show the last live-scan frame; drop it so a
		// dead scan's half-built map doesn't linger on screen.
		CFolderView *fv = (CFolderView *)theApp.m_view;
		if (fv != NULL && ::IsWindow(fv->m_hWnd)) {
			fv->ClearLiveScanLayout();
		}
		if (root != NULL) { delete root; root = NULL; }
		nameArena.Reset();
		root = cur = NULL;
		freespace = usedspace = totalspace = 0;
		m_path = "";
		dialog.DestroyWindow();
		if (resultProgress.isFailed) {
			CString message;
			message.Format(CurLang->scan_failed_format, resultProgress.firstError);
			AfxMessageBox(message, MB_OK | MB_ICONEXCLAMATION);
		}
		return 0;
	}

	root = engine.DetachResult(nameArena);
	if (root == NULL) {
		nameArena.Reset();
		root = cur = NULL;
		freespace = usedspace = totalspace = 0;
		m_path = "";
		dialog.DestroyWindow();
		return 0;
	}

	cur = root;
	ScanProgress finalProgress = engine.GetProgress();
	numfiles = finalProgress.numFiles;
	numfolders = finalProgress.numFolders;
	filespace = finalProgress.bytesScanned;

	dialog.UpdateFromProgress(finalProgress, usedspace);

	if (includespace
		&& !root->AddFileWithArena(nameArena, L"<<<<<<<<<<<<<<<<<<<<", 1, freespace, freespace, 0)) {
		delete root;
		nameArena.Reset();
		root = cur = NULL;
		freespace = usedspace = totalspace = 0;
		m_path = "";
		dialog.DestroyWindow();
		return 0;
	}

	ui64 unaccountedSpace = ComputeUnaccountedSpace(usedspace, filespace);
	if (resultProgress.isPartial && isVolumeRoot && unaccountedSpace > 0) {
		std::wstring unavailableName = L"|";
		unavailableName += CurLang->scan_unavailable;
		if (!root->AddFileWithArena(nameArena, unavailableName.c_str(),
			(ui32)unavailableName.size(), unaccountedSpace, unaccountedSpace, 0)) {
			delete root;
			nameArena.Reset();
			root = cur = NULL;
			freespace = usedspace = totalspace = 0;
			m_path = "";
			dialog.DestroyWindow();
			return 0;
		}
	}

	root->Finalize();
	dialog.DestroyWindow();
	if (resultProgress.isPartial) {
		if (frame != NULL && ::IsWindow(frame->m_hWnd)) {
			frame->SetScanNotice(resultProgress.skippedDirectories,
				resultProgress.firstError, engine.GetSkippedDirectories());
		}
	}

	if (modalwin != NULL && ::IsWindow(modalwin->m_hWnd)) {
		modalwin->SetWindowPos(&CWnd::wndTop, 0, 0, 0, 0, SWP_NOMOVE|SWP_NOSIZE);
	}

	return 1;
}

void CFolderTree::GetSpace(const CString &path)
{
	DWORD SecPerClus = 0, BytesPerSec = 0, ClusPerDisk = 0, FreeClus = 0;
	ui64 oddfree = 0, total = 0, totalfree = 0;
	BOOL gotclusters;

	typedef BOOL (WINAPI *GetFreeDiskSpaceExFunc)(LPCTSTR pathname,
		ui64 *oddfree, ui64 *total, ui64 *totalfree);

	// First, compute the cluster size (which will be needed later)
	gotclusters = GetDiskFreeSpace(path, &SecPerClus, &BytesPerSec, &FreeClus, &ClusPerDisk);
	clustersize = gotclusters ? (ui64)BytesPerSec * (ui64)SecPerClus : 1;

	// Next, load in Kernel32 and use GetDiskFreeSpaceEx to find out
	// the size of the disk. If GetDiskFreeSpaceEx doesn't exist, then
	// fall back on the values from GetDiskFreeSpace.
	HINSTANCE hLibrary = LoadLibraryW(L"KERNEL32.DLL");
	GetFreeDiskSpaceExFunc getfreediskspaceex =
		hLibrary == NULL ? NULL : (GetFreeDiskSpaceExFunc)GetProcAddress(hLibrary, "GetDiskFreeSpaceExW");
	if (getfreediskspaceex != NULL && getfreediskspaceex(path, &oddfree, &total, &totalfree)) {
		freespace = totalfree;
		totalspace = total;
	}
	else if (gotclusters) {
		freespace = clustersize * (ui64)FreeClus;
		totalspace = clustersize * (ui64)ClusPerDisk;
	}
	else {
		freespace = totalspace = 0;
	}
	if (hLibrary != NULL) FreeLibrary(hLibrary);

	usedspace = totalspace - freespace;
}

CFolder *CFolderTree::GetRoot(void)
{
	return(root);
}

CFolder *CFolderTree::SetCur(const CString &path)
{
	return(cur);
}

CFolder *CFolderTree::GetCur(void)
{
	return(cur);
}

CFolder *CFolderTree::Down(unsigned int index)
{
	if (index < cur->cur) {
		CFolder *newfolder = cur->children[index];
		if (newfolder != NULL) {
			cur = newfolder;
			return(cur);
		}
	}
	return(NULL);
}

CFolder *CFolderTree::Up(void)
{
	if (cur != root) {
		cur = cur->parent;
		return(cur);
	}
	return(NULL);
}

//////////////////////////////////////////////////////////////////////////////

IMPLEMENT_DYNCREATE(CFolderDialog, CDialog)

BEGIN_MESSAGE_MAP(CFolderDialog, CDialog)
	//{{AFX_MSG_MAP(CFolderDialog)
	ON_WM_PAINT()
	//}}AFX_MSG_MAP
END_MESSAGE_MAP()

CFolderDialog::CFolderDialog()
{
	cur_frame = 0;
	m_displayFrame = 0;
	cancelled = 0;
}

CFolderDialog::~CFolderDialog()
{
}

void CFolderDialog::OnCancel(void)
{
	cancelled = 1;
	CDialog::OnCancel();
}

void CFolderDialog::Reset(void)
{
	if (!IsWindow(m_hWnd)) return;

	cur_frame = 0;
	m_displayFrame = 0;
	cancelled = 0;

	SetWindowText(CurLang->scanning);
	SetDlgItemText(IDC_STATIC_FILESFOUND, CurLang->files_found);
	SetDlgItemText(IDC_STATIC_FOLDERSFOUND, CurLang->folders_found);
	SetDlgItemText(IDCANCEL, CurLang->cancel);
	SetDlgItemText(IDC_PATH, L"");
	SetDlgItemInt(IDC_FILES, 0);
	SetDlgItemInt(IDC_FOLDERS, 0);
	CProgressCtrl *progress = (CProgressCtrl *)GetDlgItem(IDC_LOAD_PROGRESS);
	if (progress != NULL) {
		progress->SetRange(0, 4096);
		progress->SetPos(0);
	}

	DrawScanAnimation(0);
}

CRect CFolderDialog::GetAnimationRect(void) const
{
	CRect client;
	if (!::IsWindow(m_hWnd)) return CRect(0, 0, 0, 0);
	GetClientRect(&client);

	UINT dpi = SM_GetWindowDpi(m_hWnd);
	int padX = SM_ScaleForDpi(6, dpi);
	int padY = SM_ScaleForDpi(3, dpi);

	int left = client.left + SM_ScaleForDpi(8, dpi);
	int top = client.top + SM_ScaleForDpi(20, dpi);
	int right = client.right / 3;
	int bottom = client.bottom - SM_ScaleForDpi(14, dpi);

	auto mapChildRect = [&](int id, CRect& rc) -> bool {
		CWnd* child = GetDlgItem(id);
		if (child == NULL || !::IsWindow(child->m_hWnd)) return false;
		child->GetWindowRect(&rc);
		ScreenToClient(&rc);
		return true;
	};

	CRect pathRc, filesRc, progRc;
	if (mapChildRect(IDC_PATH, pathRc)) {
		left = pathRc.left;
		top = pathRc.bottom + padY;
	}
	if (mapChildRect(IDC_STATIC_FILESFOUND, filesRc)) {
		right = filesRc.left - padX;
	}
	if (mapChildRect(IDC_LOAD_PROGRESS, progRc)) {
		bottom = progRc.top - padY;
	}

	int availW = right - left;
	int availH = bottom - top;
	if (availW <= 0 || availH <= 0) return CRect(0, 0, 0, 0);

	// Preserve the 128x48 (8:3) aspect ratio cleanly inside the available slot.
	int drawW = availW;
	int drawH = (drawW * 48) / 128;
	if (drawH > availH) {
		drawH = availH;
		drawW = (drawH * 128) / 48;
	}
	if (drawW <= 0 || drawH <= 0) return CRect(0, 0, 0, 0);

	int drawX = left;
	int drawY = top + (availH - drawH) / 2;
	return CRect(drawX, drawY, drawX + drawW, drawY + drawH);
}

void CFolderDialog::OnPaint()
{
	CPaintDC dc(this);
	CRect dest = GetAnimationRect();
	if (dest.Width() <= 0 || dest.Height() <= 0) return;

	HBITMAP frameBmp = theApp.m_scan_animation[m_displayFrame & 3];
	if (frameBmp == NULL) return;

	CDC srcdc;
	srcdc.CreateCompatibleDC(&dc);
	HGDIOBJ oldBmp = ::SelectObject(srcdc.m_hDC, frameBmp);

	int dw = dest.Width();
	int dh = dest.Height();
	if (dw % 128 == 0 && dh % 48 == 0) {
		::SetStretchBltMode(dc.m_hDC, COLORONCOLOR);
	} else {
		::SetStretchBltMode(dc.m_hDC, HALFTONE);
		::SetBrushOrgEx(dc.m_hDC, dest.left, dest.top, NULL);
	}
	dc.StretchBlt(dest.left, dest.top, dw, dh, &srcdc, 0, 0, 128, 48, SRCCOPY);
	::SelectObject(srcdc.m_hDC, oldBmp);
}

void CFolderDialog::DrawScanAnimation(ui32 frame)
{
	m_displayFrame = frame & 3;
	if (!::IsWindow(m_hWnd)) return;
	CRect dest = GetAnimationRect();
	if (dest.Width() > 0 && dest.Height() > 0) {
		InvalidateRect(&dest, FALSE);
		UpdateWindow();
	}
}

void CFolderDialog::UpdateFromProgress(const ScanProgress& progress, ui64 usedspace)
{
	if (!IsWindow(m_hWnd)) return;

	std::wstring displayPath = PathUtil::RemoveLongPathPrefix(progress.currentPath);
	SetDlgItemText(IDC_PATH, displayPath.c_str());
	SetDlgItemInt(IDC_FILES, (UINT)progress.numFiles);
	SetDlgItemInt(IDC_FOLDERS, (UINT)progress.numFolders);

	CProgressCtrl *ctrl = (CProgressCtrl *)GetDlgItem(IDC_LOAD_PROGRESS);
	if (ctrl != NULL) {
		int pos = 0;
		if (progress.isComplete) {
			pos = 4096;
		} else if (usedspace > 0 && progress.bytesScanned > 0) {
			double ratio = (double)progress.bytesScanned / (double)usedspace;
			if (ratio > 1.0) ratio = 1.0;
			if (ratio < 0.0) ratio = 0.0;
			// Use a perceptual power curve (ratio^1.5) to prevent front-loaded large files
			// from prematurely filling the progress bar before directory walking completes
			double smoothed = pow(ratio, 1.5);
			pos = (int)(smoothed * 4000.0);
			if (pos > 4000) pos = 4000;
		}
		ctrl->SetPos(pos);
	}

	cur_frame = (cur_frame + 1) & 7;
	if (!(cur_frame & 1)) {
		DrawScanAnimation(cur_frame >> 1);
	}
}
