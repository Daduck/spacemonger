#include "stdafx.h"
#include "SpaceMonger.h"
#include "FolderView.h"
#include "lang.h"
#include "SetupDlg.h"
#include "DriveDialog.h"
#include "AsyncScanEngine.h"
#include "AboutDialog.h"
#include "DpiUtil.h"

#define EXPECT(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)
static int failures;

static void TestDeletion()
{
	CStringArena arena;
	CFolder root;
	auto a = new CFolder;
	auto b = new CFolder;
	root.AddFolderWithArena(arena, L"a", 1, a, 0);
	a->AddFolderWithArena(arena, L"b", 1, b, 0);
	b->AddFileWithArena(arena, L"x", 1, 8192, 7100, 0);
	b->AddFileWithArena(arena, L"y", 1, 4096, 12, 1);
	root.Finalize();
	auto file = b->DelFile(0);
	EXPECT(file.files == 1 && file.folders == 0 && file.bytes == 8192);
	EXPECT(root.SizeTotal() == 4096);
	EXPECT(root.sizes[0] == 4096 && root.actualsizes[0] == 4096);
	EXPECT(a->sizes[0] == 4096 && a->actualsizes[0] == 4096);
	EXPECT(b->cur == 1 && b->actualsizes[0] == 12 && b->times[0] == 1);
	auto folder = root.DelFile(0);
	EXPECT(folder.files == 1 && folder.folders == 2 && folder.bytes == 4096);
	EXPECT(!root.cur && !root.SizeTotal());
}

class SettingsProbe : public CSettingsDialog {
	BOOL OnInitDialog() override {
		CSettingsDialog::OnInitDialog();
		CheckDlgButton(IDC_DISABLE_DELETE, BST_CHECKED);
		SetDlgItemInt(IDC_INFOTIP_DELAY, 761);
		SendDlgItemMessage(IDC_DENSITY, CB_SETCURSEL, 1);
		SendDlgItemMessage(IDC_LANG, CB_SETCURSEL, 2);
		OnLang();
		EXPECT(CurLang == &LangFr);
		EXPECT(!wcscmp(CurLang->properties, L"Propriétés..."));
		EXPECT(IsDlgButtonChecked(IDC_DISABLE_DELETE) == BST_CHECKED);
		EXPECT(GetDlgItemInt(IDC_INFOTIP_DELAY) == 761);
		EXPECT(SendDlgItemMessage(IDC_DENSITY, CB_GETCURSEL) == 1);
		OnCancel();
		return FALSE;
	}
};

class MissingSelectionProbe : public CSettingsDialog {
	BOOL OnInitDialog() override {
		CSettingsDialog::OnInitDialog();
		EXPECT(SendDlgItemMessage(IDC_DENSITY, CB_GETCOUNT) == 7);
		EXPECT(SendDlgItemMessage(IDC_DENSITY, CB_GETCURSEL) == 6);
		EXPECT(SendDlgItemMessage(IDC_FILE_COLOR, CB_GETCOUNT) == 12);
		for (int id : { IDC_DENSITY, IDC_FILE_COLOR, IDC_FOLDER_COLOR, IDC_LANG })
			SendDlgItemMessage(id, CB_SETCURSEL, (WPARAM)-1);
		OnLang();
		SetDlgItemInt(IDC_INFOTIP_DELAY, 40000);
		OnOK();
		return FALSE;
	}
};

static void TestSettings()
{
	EXPECT(SettingsProbe().DoModal() == IDCANCEL);
	EXPECT(CurLang == &LangUs && !theApp.m_settings.disable_delete);
	auto& settings = theApp.m_settings;
	settings.file_color = 12;
	settings.folder_color = -1;
	settings.density = 4;
	settings.nametip_delay = -1;
	settings.infotip_delay = 100000;
	settings.NormalizeDisplayOptions();
	EXPECT(settings.file_color == 0 && settings.folder_color == 0 && settings.density == 3);
	EXPECT(settings.nametip_delay == 0 && settings.infotip_delay == 99999);
	settings.lang[0] = (char)0xff;
	settings.SelectLanguage();
	EXPECT(CurLang == &LangUs && !strcmp(settings.lang, "us"));
	settings.file_color = 11;
	settings.folder_color = 2;
	EXPECT(MissingSelectionProbe().DoModal() == IDOK);
	EXPECT(settings.file_color == 11 && settings.folder_color == 2 && settings.density == 3);
	EXPECT(settings.infotip_delay == 40000 && CurLang == &LangUs);
}

class AboutProbe : public CAboutDialog {
	CString attempted, error;
	BOOL LaunchBrowser(LPCWSTR url) override {
		attempted = url;
		return FALSE;
	}
	void ShowOpenError(const CString& message) override { error = message; }
	void CheckError(LPCWSTR url) {
		EXPECT(attempted == url);
		EXPECT(error.Find(url) > 0);
		CString expected;
		expected.Format(CurLang->open_url_failed_format, url);
		EXPECT(error == expected);
	}
	BOOL OnInitDialog() override {
		CAboutDialog::OnInitDialog();
		CString label;
		GetDlgItemText(IDC_PROJECT_WEBSITE, label);
		EXPECT(label == CurLang->project_website);
		GetDlgItemText(IDC_REPORT_BUG, label);
		EXPECT(label == CurLang->report_bug);
		SendDlgItemMessage(IDC_PROJECT_WEBSITE, BM_CLICK);
		CheckError(L"https://andedammen.dk/spacemonger");
		SendDlgItemMessage(IDC_REPORT_BUG, BM_CLICK);
		CheckError(L"https://github.com/Daduck/spacemonger/issues");
		EndDialog(IDOK);
		return FALSE;
	}
};

static void TestAbout()
{
	for (auto lang = Langs; lang->name; ++lang) {
		CurLang = lang->text;
		EXPECT(AboutProbe().DoModal() == IDOK);
	}
}

class Document : public CFolderTree {
public:
	Document() {
		root = cur = new CFolder;
		m_path = L"X:\\";
		root->AddFileWithArena(nameArena, L"chosen", 6, 1ULL << 60, 17, 0);
		totalspace = 1ULL << 61;
		numfiles = 1;
		numfolders = 0;
	}
};

static void CheckDriveIcon(CListCtrl* list, int row)
{
	auto images = ListView_GetImageList(list->m_hWnd, LVSIL_NORMAL);
	LVITEM item{};
	item.mask = LVIF_IMAGE;
	item.iItem = row;
	EXPECT(list->GetItem(&item));
	int count = ImageList_GetImageCount(images);
	EXPECT(item.iImage >= 0 && item.iImage < count);

	// Check what the list actually paints, including the first image at index 0.
	CRect bounds, icon;
	list->EnsureVisible(row, FALSE);
	list->GetClientRect(&bounds);
	if (!list->GetItemRect(row, &icon, LVIR_ICON) || !icon.IntersectRect(icon, bounds)) {
		EXPECT(false);
		return;
	}
	CClientDC dc(list);
	CDC buffer;
	CBitmap bitmap;
	buffer.CreateCompatibleDC(&dc);
	bitmap.CreateCompatibleBitmap(&dc, bounds.Width(), bounds.Height());
	auto old = buffer.SelectObject(&bitmap);
	buffer.FillSolidRect(bounds, GetSysColor(COLOR_WINDOW));
	list->SendMessage(WM_PRINTCLIENT, (WPARAM)buffer.GetSafeHdc(), PRF_CLIENT | PRF_ERASEBKGND);
	auto background = buffer.GetPixel(icon.left, icon.top);
	int pixels = 0;
	for (int y = icon.top; y < icon.bottom; ++y)
		for (int x = icon.left; x < icon.right; ++x)
			if (buffer.GetPixel(x, y) != background) ++pixels;
	EXPECT(pixels > 10);
	buffer.SelectObject(old);
}

class DriveProbe : public CDriveDialog {
public:
	int expected = -2;
	BOOL OnInitDialog() override {
		CDriveDialog::OnInitDialog();
		auto list = (CListCtrl*)GetDlgItem(IDC_DRIVE_LIST);
		DWORD drives = GetLogicalDrives();
		EXPECT(list && list->GetItemCount());
		for (int i = 0; i < list->GetItemCount(); ++i) {
			auto letter = list->GetItemData(i);
			EXPECT(letter < 26 && (drives & (1u << letter)));
			drives &= ~(1u << letter);
			CString label;
			label.Format(L"%c:\\", (int)letter + 'A');
			EXPECT(list->GetItemText(i, 0) == label);
		}
		EXPECT(drives == 0);
		CheckDriveIcon(list, 0);
		// Let the system drive finish, without requiring network drives to respond.
		wchar_t windows[MAX_PATH]{};
		GetWindowsDirectoryW(windows, MAX_PATH);
		const int system = towupper(windows[0]) - L'A';
		if (system >= 0 && system < 26) {
			for (int n = 0; n < 100 && lookups[system]; ++n) {
				Sleep(20);
				OnTimer(1);
			}
			EXPECT(!lookups[system]);
			for (int i = 0; i < list->GetItemCount(); ++i)
				if (list->GetItemData(i) == (DWORD_PTR)system) CheckDriveIcon(list, i);
		}
		list->SetItemState(0, LVIS_SELECTED, LVIS_SELECTED);
		expected = (int)list->GetItemData(0);
		OnOK();
		return FALSE;
	}
};

static int answer, prompts, calls;
static HRESULT outcome;
static HRESULT SimulateShell(LPCWSTR path, HWND)
{
	EXPECT(!wcscmp(path, L"X:\\chosen"));
	++calls;
	return outcome;
}

static LRESULT CALLBACK AnswerPrompt(int code, WPARAM w, LPARAM l)
{
	if (code == HCBT_ACTIVATE) {
		HWND window = (HWND)w;
		if (::GetDlgItem(window, IDNO)) {
			++prompts;
			wchar_t text[512]{};
			::GetDlgItemText(window, 0xffff, text, _countof(text));
			EXPECT(wcsstr(text, L"X:\\chosen") && wcsstr(text, L"4.0 TB"));
			::PostMessage(::GetDlgItem(window, answer), BM_CLICK, 0, 0);
		} else if (::GetDlgItem(window, IDOK)) {
			EXPECT(false);
			::PostMessage(window, WM_COMMAND, IDOK, 0);
		}
	}
	return CallNextHookEx(nullptr, code, w, l);
}

static void TestResize()
{
	InitTipWnd(AfxGetInstanceHandle());
	auto frame = new CMainFrame;
	theApp.m_mainframe = frame;
	Document doc;
	CFolderView view;
	theApp.m_document = &doc;
	theApp.m_view = &view;
	EXPECT(frame->CFrameWnd::Create(nullptr, L"Test", WS_OVERLAPPEDWINDOW, CRect(0,0,800,600)));
	EXPECT(view.Create(frame, TRUE));
	view.SetDocument(&doc);
	view.SelectFolder(view.GetDisplayFolderFromPoint(CPoint(120,120)));
	HMENU menu = view.CreateItemMenu();
	EXPECT(GetMenuState(menu, ID_VIEW_ZOOM_IN, MF_BYCOMMAND) & MF_GRAYED);
	EXPECT(GetMenuState(menu, ID_VIEW_ZOOM_OUT, MF_BYCOMMAND) & MF_GRAYED);
	EXPECT(!(GetMenuState(menu, ID_FILE_PROPERTIES, MF_BYCOMMAND) & MF_GRAYED));
	DestroyMenu(menu);
	CString title;
	frame->GetWindowText(title);
	EXPECT(title.Find(L"chosen") >= 0);
	EXPECT(title.Find(L"1024.0 PB") >= 0);
	EXPECT(title.Find(L"50.0%") >= 0);
	doc.GetRoot()->sizes[0] = 1ULL << 42;
	view.UpdateTitleBar();
	frame->GetWindowText(title);
	EXPECT(title.Find(L"4.0 TB") >= 0);
	view.MoveWindow(0,0,640,480);
	frame->GetWindowText(title);
	EXPECT(!view.IsAnythingSelected() && title.Find(L"chosen") < 0);
	menu = view.CreateItemMenu();
	EXPECT(GetMenuState(menu, ID_FILE_PROPERTIES, MF_BYCOMMAND) & MF_GRAYED);
	EXPECT(GetMenuState(menu, ID_FILE_DELETE, MF_BYCOMMAND) & MF_GRAYED);
	DestroyMenu(menu);
	view.SelectFolder(view.GetDisplayFolderFromPoint(CPoint(120,120)));
	doc.filespace = 1ULL << 42;
	doc.GetRoot()->size_self = doc.filespace;
	auto hook = SetWindowsHookEx(WH_CBT, AnswerPrompt, nullptr, GetCurrentThreadId());
	EXPECT(hook);
	theApp.m_settings.disable_delete = TRUE;
	theApp.DeleteSelection(SimulateShell);
	EXPECT(!prompts && !calls);
	theApp.m_settings.disable_delete = FALSE;
	answer = IDNO;
	outcome = S_OK;
	theApp.DeleteSelection(SimulateShell);
	EXPECT(prompts == 1 && calls == 0 && doc.numfiles == 1);
	if (!calls && hook) {
		answer = IDYES;
		outcome = E_ABORT;
		view.SelectFolder(view.GetDisplayFolderFromPoint(CPoint(120,120)));
		theApp.DeleteSelection(SimulateShell);
		EXPECT(prompts == 2 && calls == 1 && doc.numfiles == 1);
		outcome = S_OK;
		view.SelectFolder(view.GetDisplayFolderFromPoint(CPoint(120,120)));
		theApp.DeleteSelection(SimulateShell);
		EXPECT(prompts == 3 && calls == 2 && !doc.numfiles && !doc.filespace);
		EXPECT(!view.IsAnythingSelected() && doc.GetRoot()->cur == 0);
	}
	UnhookWindowsHookEx(hook);
	view.SetDocument(nullptr);
	view.DestroyWindow();
	frame->DestroyWindow();
}

static void TestCounters()
{
	CFolderDialog dialog;
	EXPECT(dialog.Create(IDD_SCAN_DIALOG));
	dialog.Reset();
	ScanProgress progress{};
	progress.numFiles = (1ULL << 32) + 2;
	progress.numFolders = (1ULL << 32) + 1;
	dialog.UpdateFromProgress(progress, 1);
	CString files, folders;
	dialog.GetDlgItemText(IDC_FILES, files);
	dialog.GetDlgItemText(IDC_FOLDERS, folders);
	EXPECT(files == L"4294967298" && folders == L"4294967297");
	dialog.DestroyWindow();
}

static BOOL CALLBACK CancelScan(HWND window, LPARAM)
{
	if (::GetDlgItem(window, IDC_LOAD_PROGRESS))
		::SendMessage(window, WM_COMMAND, IDCANCEL, 0);
	return TRUE;
}

static void CALLBACK CancelTimer(HWND, UINT, UINT_PTR id, DWORD)
{
	KillTimer(nullptr, id);
	EnumThreadWindows(GetCurrentThreadId(), CancelScan, 0);
}

class NavigationProbe : public CFolderView {
public:
	std::wstring opened;
	void RunSelectedFile() override { if (selected) opened = BuildItemPathW(selected); }

	void CheckTips() {
		EXPECT(m_infotipwnd.SendMessage(WM_NCHITTEST) == HTTRANSPARENT);
		EXPECT(m_nametipwnd.SendMessage(WM_NCHITTEST) == HTTRANSPARENT);
		theApp.m_settings.infotip_delay = 40000;
		theApp.m_settings.nametip_delay = 99999;
		OnUpdate(GetDocument());
		EXPECT(m_infotipwnd.GetShowDelay() == 40000 && m_nametipwnd.GetShowDelay() == 99999);
		HICON icon = CopyIcon(LoadIcon(nullptr, IDI_APPLICATION));
		SetInfoTipIcon(icon);
		EXPECT(icon && m_infotipwnd.GetIcon(TRUE) == icon);
		theApp.m_settings.infotip_flags = TIP_NAME;
		OnUpdate(GetDocument());
		EXPECT(!m_tipIcon && !m_infotipwnd.GetIcon(TRUE));
		if (m_layoutNodes.empty()) { EXPECT(false); return; }
		SetupInfoTip(&m_layoutNodes.front());
		wchar_t name[32]{};
		EXPECT(::TipWnd_GetText(m_infotipwnd.m_hWnd, name, _countof(name)) > 0);
		EXPECT(!wcscmp(name, m_layoutNodes.front().name));
		theApp.m_settings.show_info_tips = theApp.m_settings.show_name_tips = FALSE;
		OnUpdate(GetDocument());
		EXPECT(!m_infotipwnd.IsWindowEnabled() && !m_nametipwnd.IsWindowEnabled());
	}

	void CheckShellIcons() {
		if (m_layoutNodes.size() != 1) { EXPECT(false); return; }
		const auto item = &m_layoutNodes.front();
		SetupInfoTip(item);
		EXPECT(m_tipIcon != nullptr);
		auto process = GetCurrentProcess();
		const auto before = GetGuiResources(process, GR_USEROBJECTS);
		for (int i = 0; i < 256; ++i) SetupInfoTip(item);
		const auto after = GetGuiResources(process, GR_USEROBJECTS);
		printf("USER objects before and after 256 shell icon lookups: %lu / %lu\n", before, after);
		EXPECT(before && after <= before + 2);
		theApp.m_settings.infotip_flags &= ~TIP_ICON;
		SetupInfoTip(item);
		EXPECT(!m_tipIcon && !m_infotipwnd.GetIcon(TRUE));
	}

	void ClickAdjacentFiles() {
		if (m_layoutNodes.size() != 2) { EXPECT(false); return; }
		auto& a = m_layoutNodes[0];
		auto& b = m_layoutNodes[1];
		OnLButtonDown(0, CPoint(a.x + a.w / 2, a.y + a.h / 2));
		EXPECT(selected == &a);
		OnLButtonDblClk(0, CPoint(b.x + b.w / 2, b.y + b.h / 2));
		EXPECT(selected == &b && opened == BuildItemPathW(&b));
	}
};

static BOOL CALLBACK CheckMonitor(HMONITOR monitor, HDC, LPRECT, LPARAM data)
{
	auto frame = reinterpret_cast<CMainFrame*>(data);
	MONITORINFO info{ sizeof(info) };
	if (!GetMonitorInfo(monitor, &info)) { EXPECT(false); return TRUE; }
	const auto& work = info.rcWork;
	EXPECT(frame->SetWindowPos(nullptr, work.left + 5, work.top + 5, 360, 300, SWP_NOZORDER | SWP_NOACTIVATE));
	EXPECT(MonitorFromWindow(frame->m_hWnd, MONITOR_DEFAULTTONULL) == monitor);
	printf("Monitor at (%ld,%ld), DPI %u\n", work.left, work.top, SM_GetWindowDpi(frame->m_hWnd));
	for (int scale : {100, 125, 150, 175}) {
		theApp.m_settings.ui_scale = scale;
		frame->ApplyUiScale();
		CRect client, notice;
		frame->GetClientRect(client);
		frame->GetDlgItem(IDC_SCAN_NOTICE)->GetWindowRect(notice);
		frame->ScreenToClient(notice);
		EXPECT(notice.left > 0 && notice.right <= client.right && notice.Width() > 0);
		EXPECT(notice.top >= 0 && notice.bottom <= client.bottom && notice.Height() > 0);
	}
	return TRUE;
}

static void TestNavigation()
{
	InitTipWnd(AfxGetInstanceHandle());
	auto frame = new CMainFrame;
	Document doc;
	auto root = doc.GetRoot();
	root->DelFile(0);
	auto child = new CFolder;
	root->AddFolderWithArena(doc.nameArena, L"nested", 6, child, 0);
	child->AddFileWithArena(doc.nameArena, L"left", 4, 400, 400, 0);
	child->AddFileWithArena(doc.nameArena, L"right", 5, 400, 400, 0);
	root->Finalize();
	NavigationProbe view;
	theApp.m_settings.animated_zoom = FALSE;
	theApp.m_mainframe = frame;
	theApp.m_document = &doc;
	theApp.m_view = &view;
	EXPECT(frame->CFrameWnd::Create(nullptr, L"Test", WS_OVERLAPPEDWINDOW, CRect(0,0,800,600)));
	EXPECT(view.Create(frame, TRUE));
	view.SetDocument(&doc);
	frame->SetScanNotice(2, ERROR_ACCESS_DENIED, {});
	CurLang = &LangFr;
	frame->ReloadLanguage();
	CString actual, expected;
	expected.Format(CurLang->scan_partial_button_format, 2ULL);
	frame->GetDlgItemText(IDC_SCAN_NOTICE, actual);
	EXPECT(actual == expected);
	frame->GetSystemMenu(FALSE)->GetMenuString(ID_APP_ABOUT, actual, MF_BYCOMMAND);
	EXPECT(actual.Find(CurLang->about_spacemonger) >= 0);
	EXPECT(EnumDisplayMonitors(nullptr, nullptr, CheckMonitor, reinterpret_cast<LPARAM>(frame)));
	theApp.m_settings.ui_scale = 0;
	frame->MoveWindow(0, 0, 800, 600);
	frame->ApplyUiScale();
	frame->ClearScanNotice();
	view.ZoomIn(view.GetDisplayFolderFromPoint(CPoint(1,1)));
	EXPECT(view.zoomlevel == 1);
	view.CheckTips();
	view.ClickAdjacentFiles();
	EXPECT(SetTimer(nullptr, 0, 10, CancelTimer));
	Sleep(20);
	theApp.ScanDrive(L".\\");
	EXPECT(doc.GetRoot() == root && view.zoomlevel == 1);
	EXPECT(view.selected && view.BuildItemPathW(view.selected) == view.opened);
	// Closing the main frame during a rescan releases the frame inside the
	// message pump. ScanDrive must not try to rebuild the destroyed view.
	theApp.m_pMainWnd = frame;
	EXPECT(frame->PostMessage(WM_CLOSE));
	theApp.ScanDrive(L".\\");
	EXPECT(!theApp.m_pMainWnd && !view.GetSafeHwnd() && !view.GetDocument());
	EXPECT(doc.GetRoot() == root);
}

// Only the explicit "recycle" mode submits a real file to the Windows shell.
// Never accept a path from the command line or approve a shell prompt.
static CString fixturePath;
static LRESULT CALLBACK ConfirmFixture(int code, WPARAM w, LPARAM l)
{
	if (code == HCBT_ACTIVATE && !fixturePath.IsEmpty()) {
		const HWND window = (HWND)w;
		wchar_t title[128]{}, text[1024]{};
		::GetWindowText(window, title, _countof(title));
		::GetDlgItemText(window, 0xffff, text, _countof(text));
		if (::GetWindow(window, GW_OWNER) == theApp.m_mainframe->m_hWnd &&
			!wcscmp(title, CurLang->del_title) && wcsstr(text, fixturePath.GetString())) {
			fixturePath.Empty();
			::PostMessage(::GetDlgItem(window, IDYES), BM_CLICK, 0, 0);
		}
	}
	return CallNextHookEx(nullptr, code, w, l);
}

static void TestRecycle(Document& doc, const CString& file)
{
	InitTipWnd(AfxGetInstanceHandle());
	auto frame = new CMainFrame;
	NavigationProbe view;
	theApp.m_mainframe = frame;
	theApp.m_view = &view;
	theApp.m_document = &doc;
	EXPECT(frame->CFrameWnd::Create(nullptr, L"Test", WS_OVERLAPPEDWINDOW, CRect(0,0,800,600)));
	EXPECT(view.Create(frame, TRUE));
	view.SetDocument(&doc);
	view.CheckShellIcons();
	view.SelectFolder(view.GetDisplayFolderFromPoint(CPoint(120,120)));
	if (view.selected && view.BuildItemPathW(view.selected) == file.GetString() && !failures) {
		fixturePath = file;
		auto hook = SetWindowsHookEx(WH_CBT, ConfirmFixture, nullptr, GetCurrentThreadId());
		EXPECT(hook);
		if (hook) {
			theApp.OnFileDelete();
			UnhookWindowsHookEx(hook);
		}
		EXPECT(fixturePath.IsEmpty());
		EXPECT(GetFileAttributes(file) == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_FILE_NOT_FOUND);
		EXPECT(!view.selected && !doc.numfiles && !doc.filespace && !doc.GetRoot()->cur);
	} else EXPECT(false);
	view.SetDocument(nullptr);
	view.DestroyWindow();
	frame->DestroyWindow();
	theApp.m_view = nullptr;
	theApp.m_mainframe = nullptr;
	theApp.m_document = nullptr;
}

static void TestCommit(bool recycle = false)
{
	wchar_t temp[MAX_PATH]{}, unique[MAX_PATH]{};
	DWORD length = GetTempPath(MAX_PATH, temp);
	if (recycle) {
		wchar_t volume[MAX_PATH]{};
		if (!length || length >= MAX_PATH || !GetVolumePathName(temp, volume, MAX_PATH) ||
			GetDriveType(volume) != DRIVE_FIXED) { EXPECT(false); return; }
	}
	if (!length || length >= MAX_PATH || !GetTempFileName(temp, L"sma", 0, unique) ||
		!DeleteFile(unique) || !CreateDirectory(unique, nullptr)) { EXPECT(false); return; }
	CString path = CString(unique) + L"\\";
	CString file = path + (recycle ? L"SpaceMonger-QA.txt" : L"EXACT.TXT");
	HANDLE handle = CreateFile(file, GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr);
	if (handle == INVALID_HANDLE_VALUE) { RemoveDirectory(unique); EXPECT(false); return; }
	DWORD written = 0;
	EXPECT(WriteFile(handle, "abc", 3, &written, nullptr) && written == 3);
	CloseHandle(handle);
	Document doc;
	EXPECT(doc.LoadTree(path, !recycle, nullptr));
	EXPECT(doc.numfiles == 1 && doc.numfolders == 0 && doc.m_path == path);
	auto root = doc.GetRoot();
	if (recycle) {
		printf("Fixture directory: %ls\n", unique);
		fflush(stdout);
		EXPECT(root && root->cur == 1 && root->SizeTotal() == doc.filespace && doc.filespace > 0);
		if (!failures) TestRecycle(doc, file);
		if (failures) DeleteFile(file);
	} else {
		EXPECT(root && root->cur == 2 && root->SizeTotal() == doc.filespace + doc.freespace);
		EXPECT(root && root->cur && !wcscmp(root->names[0], L"EXACT.TXT"));
		EXPECT(DeleteFile(file));
	}
	EXPECT(doc.LoadTree(doc.m_path, FALSE, nullptr));
	EXPECT(doc.GetRoot() && !doc.GetRoot()->cur && !doc.numfiles);
	EXPECT(RemoveDirectory(unique));
}

static void TestCancel()
{
	Document doc;
	auto previous = doc.GetRoot();
	EXPECT(SetTimer(nullptr, 0, 10, CancelTimer));
	Sleep(20);
	EXPECT(!doc.LoadTree(L".\\", TRUE, nullptr));
	EXPECT(doc.GetRoot() == previous && doc.m_path == L"X:\\");

	// A posted quit request without window destruction is a separate path.
	// It must reach the outer message loop with its original exit code.
	PostQuitMessage(7);
	EXPECT(!doc.LoadTree(L".\\", TRUE, nullptr));
	MSG message{};
	while (PeekMessage(&message, nullptr, 0, 0, PM_REMOVE))
		if (message.message == WM_QUIT) break;
	EXPECT(message.message == WM_QUIT && message.wParam == 7);
	EXPECT(doc.GetRoot() == previous && doc.m_path == L"X:\\");
}

int main(int argc, char** argv)
{
	if (argc != 2 || !AfxWinInit(GetModuleHandle(nullptr), nullptr, GetCommandLine(), 0)) return 2;
	InitCommonControls();
	theApp.m_settings.Reset();
	if (!strcmp(argv[1], "deletion")) TestDeletion();
	else if (!strcmp(argv[1], "settings")) TestSettings();
	else if (!strcmp(argv[1], "about")) TestAbout();
	else if (!strcmp(argv[1], "navigation")) TestNavigation();
	else if (!strcmp(argv[1], "drives")) { DriveProbe dialog; auto result = dialog.DoModal(); EXPECT(result == dialog.expected); }
	else if (!strcmp(argv[1], "resize")) TestResize();
	else if (!strcmp(argv[1], "counters")) TestCounters();
	else if (!strcmp(argv[1], "commit")) TestCommit();
	else if (!strcmp(argv[1], "recycle")) TestCommit(true);
	else if (!strcmp(argv[1], "cancel")) TestCancel();
	else return 2;
	return failures ? 1 : 0;
}
