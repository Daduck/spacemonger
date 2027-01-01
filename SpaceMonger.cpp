
#include "StdAfx.h"
#include "SpaceMonger.h"
#include "Lang.h"
#include "MainFrm.h"
#include "FolderTree.h"
#include "FolderView.h"
#include "DriveDialog.h"
#include "SetupDlg.h"
#include "TipWnd.h"
#include "AboutDialog.h"
#include "CommandPolicy.h"
#include "PathUtil.h"
#include "DpiUtil.h"
#include <shobjidl.h>
#include <ctype.h>
#include <algorithm>

/////////////////////////////////////////////////////////////////////////////
// The primary CSpaceMonger object

CSpaceMonger theApp;

/////////////////////////////////////////////////////////////////////////////
// CApp

BEGIN_MESSAGE_MAP(CSpaceMonger, CWinApp)
	//{{AFX_MSG_MAP(CSpaceMonger)
	ON_COMMAND(ID_APP_ABOUT, OnAbout)
	ON_COMMAND(ID_APP_EXIT, OnAppExit)
	ON_COMMAND(ID_FILE_OPEN, OnFileOpen)
	ON_COMMAND(ID_FILE_REFRESH, OnFileRefresh)
	ON_COMMAND(ID_FILE_RUN, OnFileRun)
	ON_COMMAND(ID_FILE_DELETE, OnFileDelete)
	ON_COMMAND(ID_FILE_PROPERTIES, OnFileProperties)
	ON_COMMAND(ID_VIEW_ZOOM_FULL, OnZoomFull)
	ON_COMMAND(ID_VIEW_ZOOM_IN, OnZoomIn)
	ON_COMMAND(ID_VIEW_ZOOM_OUT, OnZoomOut)


	ON_COMMAND(ID_VIEW_FREE, OnShowFree)
	ON_COMMAND(ID_SETTINGS, OnSettings)
	//}}AFX_MSG_MAP
	ON_UPDATE_COMMAND_UI_RANGE(100, 41000, OnIgnoreUpdate)
END_MESSAGE_MAP()

CSpaceMonger::CSpaceMonger()
{
	m_document = NULL;
}

CSpaceMonger::~CSpaceMonger()
{
}

BOOL CSpaceMonger::InitInstance()
{
	INITCOMMONCONTROLSEX icex;
	icex.dwSize = sizeof(INITCOMMONCONTROLSEX);
	icex.dwICC = ICC_WIN95_CLASSES | ICC_PROGRESS_CLASS | ICC_LISTVIEW_CLASSES;
	if (!InitCommonControlsEx(&icex)) return FALSE;

	int i;

	InitTipWnd(AfxGetInstanceHandle());

	// Load in the settings from the Registry.  If there were no settings,
	// we load defaults.  Once we've got them, save them back, which sounds
	// odd, but it will end up creating the necessary entries if they don't
	// exist.
	m_settings.Load();
	m_settings.Save();

	int showcmd = m_settings.showcmd;
	RECT rect = m_settings.rect;
	if (!m_settings.save_pos) {
		showcmd = SW_SHOWNORMAL;
		rect.top = rect.left = CW_USEDEFAULT;
		rect.right = rect.bottom = 0;	// This is actually CW_USEDEFAULT because of a bug
										// in CFrameWnd::Create()
	}

	// Create the main window
	m_mainframe = new CMainFrame;
	if (!m_mainframe->CFrameWnd::Create(NULL, L"SpaceMonger", WS_OVERLAPPEDWINDOW, rect)) {
		// MFC deletes the frame in PostNcDestroy, including failed creation.
		m_mainframe = nullptr;
		return FALSE;
	}
	m_pMainWnd = m_mainframe;

	// Create the one and only document
	m_document = new CFolderTree;
	if (!m_document->Create()) return FALSE;

	// Create the main document view
	m_view = new CFolderView;
	if (!m_view->Create(m_mainframe, 1)) return FALSE;
	m_view->SetDocument(m_document);
	m_view->SetFocus();

	// Load in the animations
	static int anim_name[4] = {
		IDB_SCAN1, IDB_SCAN2, IDB_SCAN3, IDB_SCAN4,
	};
	for (i = 0; i < 4; i++)
		m_scan_animation[i] = (HBITMAP)LoadImage(m_hInstance,
			MAKEINTRESOURCE(anim_name[i]), IMAGE_BITMAP, 128, 48,
			LR_LOADTRANSPARENT|LR_LOADMAP3DCOLORS);

	m_mainframe->SetWindowText(L"SpaceMonger");
	m_mainframe->ShowWindow(showcmd);
	m_mainframe->UpdateWindow();
	m_mainframe->RecalcLayout();

	return(TRUE);
}

int CSpaceMonger::ExitInstance()
{
	if (m_view && m_view->GetDocument()) m_settings.Save();

	// m_pMainWnd is auto-deleted by the framework
	delete m_view;
	delete m_document;
	for (auto bitmap : m_scan_animation)
		if (bitmap) ::DeleteObject(bitmap);

	return(0);
}

void CSpaceMonger::OnAppExit(void)
{
	CWinApp::OnAppExit();
}

void CSpaceMonger::OnFileOpen(void)
{
	CDriveDialog drvdialog;
	int drive = (int)drvdialog.DoModal();
	if (drive == -1) return;

	CString path;
	path.Format(L"%c:\\", (wchar_t)(drive + 'A'));
	ScanDrive(path);
}

void CSpaceMonger::OnFileRefresh(void)
{
	ScanDrive(((CFolderTree*)m_document)->m_path);
}

void CSpaceMonger::ScanDrive(const CString& path)
{
	CFolderTree *ft = (CFolderTree *)m_document;
	auto view = static_cast<CFolderView*>(m_view);
	const auto previous = view->CaptureViewState();
	const HWND frameWindow = m_mainframe->GetSafeHwnd();
	m_mainframe->EnableWindow(0);
	m_view->SetDocument(NULL);
	m_view->UpdateWindow();

	// LoadTree preserves the previous model only on failure or cancellation.
	const BOOL loaded = ft->LoadTree(path, 1, m_mainframe);
	// The scan pumps messages. WM_CLOSE can destroy both windows and MFC
	// can delete the frame before the scan returns to us.
	if (!::IsWindow(frameWindow) || !::IsWindow(view->GetSafeHwnd())) return;
	if (loaded)
		view->SetDocument(ft);
	else
		view->RestoreViewState(ft, previous);
	m_mainframe->EnableWindow(1);
}

void CSpaceMonger::OnFileRun(void)
{
	CFolderView *fv = (CFolderView *)m_view;
	CFolderTree *ft = (CFolderTree *)m_document;

	if (fv == NULL || ft == NULL || fv->selected == NULL) return;

	std::wstring title = fv->BuildItemPathW(fv->selected);
	std::wstring path = fv->BuildContainerPathW(fv->selected);

	if ((INT_PTR)ShellExecuteW(NULL, NULL, title.c_str(), NULL, path.c_str(), SW_SHOWDEFAULT) <= 32)
		AfxMessageBox(CurLang->open_failed);
}

static HRESULT DeleteShellItem(LPCWSTR itemPath, HWND owner)
{
	const std::wstring path(itemPath);
	HRESULT initResult = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
	char uninitialize = initResult == S_OK || initResult == S_FALSE;
	IShellItem *item = NULL;
	IFileOperation *operation = NULL;
	HRESULT result;

	if (FAILED(initResult) && initResult != RPC_E_CHANGED_MODE)
		return initResult;

	result = SHCreateItemFromParsingName(path.c_str(), NULL, IID_PPV_ARGS(&item));
	if (FAILED(result)) {
		std::wstring preparedPath = PathUtil::PrepareLongPath(path);
		if (preparedPath != path)
			result = SHCreateItemFromParsingName(preparedPath.c_str(), NULL, IID_PPV_ARGS(&item));
	}
	if (SUCCEEDED(result))
		result = CoCreateInstance(CLSID_FileOperation, NULL, CLSCTX_INPROC_SERVER,
			IID_PPV_ARGS(&operation));
	if (SUCCEEDED(result))
		result = operation->SetOwnerWindow(owner);
	if (SUCCEEDED(result))
		result = operation->SetOperationFlags(
			FOF_ALLOWUNDO | FOFX_RECYCLEONDELETE | FOF_WANTNUKEWARNING);
	if (SUCCEEDED(result))
		result = operation->DeleteItem(item, NULL);
	if (SUCCEEDED(result))
		result = operation->PerformOperations();
	if (SUCCEEDED(result)) {
		BOOL aborted = FALSE;
		result = operation->GetAnyOperationsAborted(&aborted);
		if (SUCCEEDED(result) && aborted)
			result = E_ABORT;
	}

	if (operation != NULL)
		operation->Release();
	if (item != NULL)
		item->Release();
	if (uninitialize)
		CoUninitialize();
	return result;
}

void CSpaceMonger::OnFileDelete(void)
{
	DeleteSelection(DeleteShellItem);
}

void CSpaceMonger::DeleteSelection(HRESULT (*removeItem)(LPCWSTR, HWND))
{
	CFolderView *fv = (CFolderView *)m_view;
	CFolderTree *ft = (CFolderTree *)m_document;

	if (fv == NULL || ft == NULL ||
		!SM_CanDeleteSelection(m_settings.disable_delete, fv->selected != NULL)) return;

	// Modal dialogs and Shell operations may dispatch WM_SIZE and invalidate
	// the layout. Keep the model identity, never a pointer into the layout.
	CFolder* folder = fv->selected->source;
	const unsigned index = fv->selected->index;
	if (!folder || index >= folder->cur || fv->selected->IsSpecial()) return;
	const auto title = fv->BuildItemPathW(fv->selected);
	CString message;
	message.Format(CurLang->delete_prompt, title.c_str(),
		FormatDiskSize(folder->sizes[index]).GetString());
	if (::MessageBoxW(m_mainframe->m_hWnd, message, CurLang->del_title,
		MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;

	const HRESULT result = removeItem(title.c_str(), m_mainframe->m_hWnd);
	if (result == E_ABORT || result == HRESULT_FROM_WIN32(ERROR_CANCELLED) ||
		result == HRESULT_FROM_WIN32(ERROR_OPERATION_ABORTED) || result == COPYENGINE_E_USER_CANCELLED)
		return;
	if (FAILED(result)) {
		AfxMessageBox(CurLang->delete_failed, MB_OK | MB_ICONEXCLAMATION);
		return;
	}

	fv->SelectFolder(nullptr);
	const auto removed = folder->DelFile(index);
	ft->numfiles -= removed.files;
	ft->numfolders -= removed.folders;
	ft->filespace -= removed.bytes;
	// Recycling on the same volume need not release any free space.
	if (m_settings.auto_rescan)
		OnFileRefresh();
	else
		fv->OnUpdate(m_document);
}

void CSpaceMonger::OnZoomIn(void)
{
	((CFolderView *)m_view)->ZoomIn(((CFolderView *)m_view)->selected);
}

void CSpaceMonger::OnZoomOut(void)
{
	((CFolderView *)m_view)->ZoomOut();
}

void CSpaceMonger::OnZoomFull(void)
{
	((CFolderView *)m_view)->ZoomFull();
}

void CSpaceMonger::OnShowFree(void)
{
	CFolderView *fv = (CFolderView *)m_view;
	CMainFrame *mf = (CMainFrame *)m_mainframe;
	if (fv == NULL || mf == NULL) return;

	BOOL showfreespace = !fv->showfreespace;
	mf->m_toolbar.EnableState(CMainToolBar::ViewFree, showfreespace);
	fv->ShowFreeSpace(showfreespace);
}

void CSpaceMonger::OnSettings(void)
{
	CSettingsDialog settingsdialog;
	if (settingsdialog.DoModal() == IDOK) {
		m_settings.Save();
		((CMainFrame *)m_mainframe)->ReloadLanguage();
		if (m_view != NULL && m_document != NULL) {
			m_view->OnUpdate(m_document);
			((CFolderView *)m_view)->UpdateTitleBar();
		}
	}
}

void CSpaceMonger::OnFileProperties(void)
{
	CFolderView *fv = (CFolderView *)m_view;
	CFolderTree *ft = (CFolderTree *)m_document;

	if (fv == NULL || ft == NULL || fv->selected == NULL) return;

	std::wstring path = fv->BuildItemPathW(fv->selected);

	SHELLEXECUTEINFOW si;
	ZeroMemory(&si, sizeof(si));
	si.cbSize = sizeof(si);
	si.hwnd = fv->GetSafeHwnd();
	si.nShow = SW_SHOW;
	si.fMask  = SEE_MASK_INVOKEIDLIST;
	si.lpVerb = L"properties";
	si.lpFile = path.c_str();
	if (!ShellExecuteExW(&si))
		AfxMessageBox(CurLang->properties_failed);
}

void CSpaceMonger::OnAbout()
{
	CAboutDialog about;
	about.DoModal();
}

void CSpaceMonger::OnIgnoreUpdate(CCmdUI *ui)
{
	GeneralIgnoreUpdate(ui);
}

void GeneralIgnoreUpdate(CCmdUI *ui)
{
	CFolderView *fv = (CFolderView *)theApp.m_view;
	const TreemapNode *cur = fv->selected;
	int zoom = fv->zoomlevel;

	if (ui->m_nID == ID_FILE_DELETE) {
		if (!SM_CanDeleteSelection(theApp.m_settings.disable_delete, cur != NULL))
			ui->Enable(0);
	}
	else if (ui->m_nID == ID_FILE_RUN) {
		if (cur == NULL) ui->Enable(0);
	}
	else if (ui->m_nID == ID_FILE_PROPERTIES) {
		if (cur == NULL) ui->Enable(0);
	}
	else if (ui->m_nID == ID_FILE_REFRESH) {
		CFolderTree *ft = (CFolderTree *)theApp.m_document;
		if (ft == NULL || ft->GetRoot() == NULL) ui->Enable(0);
	}
	else if (ui->m_nID == ID_VIEW_FREE) {
		CFolderTree *ft = (CFolderTree *)theApp.m_document;
		ui->SetCheck(fv->showfreespace);
		if (ft == NULL || ft->GetRoot() == NULL) ui->Enable(0);
	}
	else if (ui->m_nID == ID_VIEW_ZOOM_IN) {
		if (cur == NULL || (cur->flags & 1) == 0)
			ui->Enable(0);
	}
	else if (ui->m_nID == ID_VIEW_ZOOM_OUT || ui->m_nID == ID_VIEW_ZOOM_FULL) {
		if (zoom == 0) ui->Enable(0);
	}
}

/////////////////////////////////////////////////////////////////////////////
//  Application Settings
//

void CCurrentSettings::Reset(void)
{
	density = 0;
	file_color = 0;
	folder_color = 0;
	auto_rescan = 0;
	animated_zoom = 1;
	disable_delete = 0;
	bias = 0;
	show_name_tips = 1;
	nametip_delay = 125;
	show_info_tips = 1;
	rollover_box = 0;
	infotip_flags = TIP_DATE|TIP_SIZE|TIP_ICON;
	infotip_delay = 250;
	rect.left = rect.right = rect.top = rect.bottom = CW_USEDEFAULT;
	showcmd = SW_SHOWNORMAL;
	save_pos = 0;
	lang[0] = 'u';
	lang[1] = 's';
	lang[2] = '\0';
	lang[3] = '\0';
	ui_scale = 0;
}

void CCurrentSettings::Load(void)
{
	HKEY key;
	Reset();
	if (RegOpenKey(HKEY_CURRENT_USER, L"Software\\65\\SpaceMonger\\1.3", &key) != ERROR_SUCCESS)
		return;

	DWORD size = sizeof(density);
	DWORD type;
	RegQueryValueEx(key, L"density",				NULL, &type, (unsigned char *)&density, &size);
	size = sizeof(file_color);
	RegQueryValueEx(key, L"file_color",			NULL, &type, (unsigned char *)&file_color, &size);
	size = sizeof(folder_color);
	RegQueryValueEx(key, L"folder_color",		NULL, &type, (unsigned char *)&folder_color, &size);
	size = sizeof(auto_rescan);
	RegQueryValueEx(key, L"auto_rescan",			NULL, &type, (unsigned char *)&auto_rescan, &size);
	size = sizeof(animated_zoom);
	RegQueryValueEx(key, L"animated_zoom",		NULL, &type, (unsigned char *)&animated_zoom, &size);
	size = sizeof(disable_delete);
	RegQueryValueEx(key, L"disable_delete",		NULL, &type, (unsigned char *)&disable_delete, &size);
	size = sizeof(save_pos);
	RegQueryValueEx(key, L"save_pos",			NULL, &type, (unsigned char *)&save_pos, &size);
	size = sizeof(bias);
	RegQueryValueEx(key, L"bias",				NULL, &type, (unsigned char *)&bias, &size);
	size = sizeof(show_name_tips);
	RegQueryValueEx(key, L"show_name_tips",		NULL, &type, (unsigned char *)&show_name_tips, &size);
	size = sizeof(rollover_box);
	RegQueryValueEx(key, L"show_rollover_box",	NULL, &type, (unsigned char *)&rollover_box, &size);
	size = sizeof(show_info_tips);
	RegQueryValueEx(key, L"show_info_tips",		NULL, &type, (unsigned char *)&show_info_tips, &size);
	size = sizeof(nametip_delay);
	RegQueryValueEx(key, L"nametip_delay",		NULL, &type, (unsigned char *)&nametip_delay, &size);
	size = sizeof(infotip_flags);
	RegQueryValueEx(key, L"infotip_flags",		NULL, &type, (unsigned char *)&infotip_flags, &size);
	size = sizeof(infotip_delay);
	RegQueryValueEx(key, L"infotip_delay",		NULL, &type, (unsigned char *)&infotip_delay, &size);
	size = sizeof(rect.left);
	RegQueryValueEx(key, L"window_rect.left",	NULL, &type, (unsigned char *)&rect.left, &size);
	size = sizeof(rect.top);
	RegQueryValueEx(key, L"window_rect.top",		NULL, &type, (unsigned char *)&rect.top, &size);
	size = sizeof(rect.right);
	RegQueryValueEx(key, L"window_rect.right",	NULL, &type, (unsigned char *)&rect.right, &size);
	size = sizeof(rect.bottom);
	RegQueryValueEx(key, L"window_rect.bottom",	NULL, &type, (unsigned char *)&rect.bottom, &size);
	size = sizeof(showcmd);
	RegQueryValueEx(key, L"window_showcmd",		NULL, &type, (unsigned char *)&showcmd, &size);
	size = sizeof(lang);
	RegQueryValueExA(key, "lang",				NULL, &type, (unsigned char *)&lang, &size);
	size = sizeof(ui_scale);
	RegQueryValueEx(key, L"ui_scale",			NULL, &type, (unsigned char *)&ui_scale, &size);
	RegCloseKey(key);

	ui_scale = SM_NormalizeUiScale(ui_scale);

	NormalizeDisplayOptions();

	auto_rescan = !!auto_rescan;
	animated_zoom = !!animated_zoom;
	disable_delete = !!disable_delete;
	save_pos = !!save_pos;

	rollover_box = !!rollover_box;

	show_name_tips = !!show_name_tips;

	show_info_tips = !!show_info_tips;
	infotip_flags &= TIP_PATH|TIP_NAME|TIP_ICON|TIP_DATE|TIP_SIZE|TIP_ATTRIB;

	if (bias < -20) bias = -20;
	if (bias > 20) bias = 20;

	// Ensure that the window's provided rectangle has at least a little of
	// its area visible to the end-user on the nearest monitor's work area.
	RECT workArea = SM_GetMonitorWorkAreaForRect(rect);
	rect = SM_ClampRectToWorkArea(rect, workArea, 8);

	// Ensure that the window's placement is comprehensible.
	if (showcmd != SW_SHOWMINIMIZED && showcmd != SW_SHOWMAXIMIZED
		&& showcmd != SW_SHOWNORMAL)
		showcmd = SW_SHOWNORMAL;

	SelectLanguage();
}

void CCurrentSettings::NormalizeDisplayOptions()
{
	density = (std::clamp)(density, -3, 3);
	file_color = ValidColor(file_color);
	folder_color = ValidColor(folder_color);
	nametip_delay = (std::clamp)(nametip_delay, 0, 99999);
	infotip_delay = (std::clamp)(infotip_delay, 0, 99999);
}

void CCurrentSettings::SelectLanguage()
{
	// Find the language in the list of languages.  If it's not found,
	// try US English.
	lang[0] = static_cast<char>(tolower(static_cast<unsigned char>(lang[0])));
	lang[1] = static_cast<char>(tolower(static_cast<unsigned char>(lang[1])));
	lang[2] = '\0';
	lang[3] = '\0';
	int i;
	CurLang = NULL;
	for (i = 0; Langs[i].name != NULL; i++) {
		if (lang[0] == Langs[i].abbrev[0] && lang[1] == Langs[i].abbrev[1]) {
			CurLang = Langs[i].text;
			break;
		}
	}
	if (CurLang == NULL) {
		CurLang = Langs[0].text;
		lang[0] = Langs[0].abbrev[0];
		lang[1] = Langs[0].abbrev[1];
		lang[2] = '\0';
		lang[3] = '\0';
	}
}

void CCurrentSettings::Save(void)
{
	HKEY key;
	if (RegCreateKey(HKEY_CURRENT_USER, L"Software\\65\\SpaceMonger\\1.3", &key) != ERROR_SUCCESS)
		return;
	DWORD size;
	size = sizeof(density);
	RegSetValueEx(key, L"density",			NULL, REG_DWORD, (unsigned char *)&density, size);
	size = sizeof(file_color);
	RegSetValueEx(key, L"file_color",		NULL, REG_DWORD, (unsigned char *)&file_color, size);
	size = sizeof(folder_color);
	RegSetValueEx(key, L"folder_color",		NULL, REG_DWORD, (unsigned char *)&folder_color, size);
	size = sizeof(auto_rescan);
	RegSetValueEx(key, L"auto_rescan",		NULL, REG_DWORD, (unsigned char *)&auto_rescan, size);
	size = sizeof(animated_zoom);
	RegSetValueEx(key, L"animated_zoom",		NULL, REG_DWORD, (unsigned char *)&animated_zoom, size);
	size = sizeof(disable_delete);
	RegSetValueEx(key, L"disable_delete",	NULL, REG_DWORD, (unsigned char *)&disable_delete, size);
	size = sizeof(save_pos);
	RegSetValueEx(key, L"save_pos",			NULL, REG_DWORD, (unsigned char *)&save_pos, size);
	size = sizeof(bias);
	RegSetValueEx(key, L"bias",				NULL, REG_DWORD, (unsigned char *)&bias, size);
	size = sizeof(show_name_tips);
	RegSetValueEx(key, L"show_name_tips",	NULL, REG_DWORD, (unsigned char *)&show_name_tips, size);
	size = sizeof(rollover_box);
	RegSetValueEx(key, L"show_rollover_box",	NULL, REG_DWORD, (unsigned char *)&rollover_box, size);
	size = sizeof(show_info_tips);
	RegSetValueEx(key, L"show_info_tips",	NULL, REG_DWORD, (unsigned char *)&show_info_tips, size);
	size = sizeof(nametip_delay);
	RegSetValueEx(key, L"nametip_delay",		NULL, REG_DWORD, (unsigned char *)&nametip_delay, size);
	size = sizeof(infotip_flags);
	RegSetValueEx(key, L"infotip_flags",		NULL, REG_DWORD, (unsigned char *)&infotip_flags, size);
	size = sizeof(infotip_delay);
	RegSetValueEx(key, L"infotip_delay",		NULL, REG_DWORD, (unsigned char *)&infotip_delay, size);
	size = sizeof(rect.left);
	RegSetValueEx(key, L"window_rect.left",	NULL, REG_DWORD, (unsigned char *)&rect.left, size);
	size = sizeof(rect.top);
	RegSetValueEx(key, L"window_rect.top",	NULL, REG_DWORD, (unsigned char *)&rect.top, size);
	size = sizeof(rect.right);
	RegSetValueEx(key, L"window_rect.right",	NULL, REG_DWORD, (unsigned char *)&rect.right, size);
	size = sizeof(rect.bottom);
	RegSetValueEx(key, L"window_rect.bottom",NULL, REG_DWORD, (unsigned char *)&rect.bottom, size);
	size = sizeof(showcmd);
	RegSetValueEx(key, L"window_showcmd",	NULL, REG_DWORD, (unsigned char *)&showcmd, size);
	size = sizeof(lang);
	RegSetValueExA(key, "lang",				NULL, REG_SZ, (unsigned char *)&lang, 3);
	size = sizeof(ui_scale);
	RegSetValueEx(key, L"ui_scale",			NULL, REG_DWORD, (unsigned char *)&ui_scale, size);
	RegCloseKey(key);
}
