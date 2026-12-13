#include "stdafx.h"
#include "spacemonger.h"
#include "DriveDialog.h"
#include "Lang.h"
#include "DpiUtil.h"

// No HWND or MFC state crosses threads. A slow shell lookup can outlive
// the dialog. Its last owner releases the icon even after early cancellation.
struct DriveLookup {
	wchar_t path[4] = L"A:\\";
	SHFILEINFOW info{};
	LONG ready = 0;
	~DriveLookup() { if (info.hIcon) DestroyIcon(info.hIcon); }
};

namespace {

DWORD WINAPI LoadDriveInfo(LPVOID context)
{
	std::unique_ptr<std::shared_ptr<DriveLookup>> owner(
		static_cast<std::shared_ptr<DriveLookup>*>(context));
	auto& drive = **owner;
	HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
	if (SUCCEEDED(init)) {
		SHGetFileInfoW(drive.path, 0, &drive.info, sizeof(drive.info), SHGFI_DISPLAYNAME | SHGFI_ICON);
		CoUninitialize();
	}
	InterlockedExchange(&drive.ready, 1);
	return 0;
}

int GetDriveIndex(CListCtrl *list, int item)
{
	const DWORD_PTR driveIndex = list->GetItemData(item);
	if (driveIndex > static_cast<DWORD_PTR>('Z' - 'A')) {
		ASSERT(FALSE);
		return -1;
	}
	return static_cast<int>(driveIndex);
}

}

CDriveDialog::CDriveDialog(CWnd* pParent)
	: CDialog(IDD_OPEN_DIALOG, pParent)
{
}

BEGIN_MESSAGE_MAP(CDriveDialog, CDialog)
	//{{AFX_MSG_MAP(CDriveDialog)
	ON_WM_TIMER()
	ON_NOTIFY(NM_DBLCLK, IDC_DRIVE_LIST, OnDriveDblClk)
	//}}AFX_MSG_MAP
END_MESSAGE_MAP()

void CDriveDialog::OnDriveDblClk(NMHDR *pNotifyStruct, LRESULT *result)
{
	*result = 0;
	OnOK();
}

void CDriveDialog::OnOK()
{
	auto list = (CListCtrl*)GetDlgItem(IDC_DRIVE_LIST);
	if (!list) { EndDialog(-1); return; }
	int row = list->GetNextItem(-1, LVNI_SELECTED);
	if (row >= 0) EndDialog(GetDriveIndex(list, row));
}

void CDriveDialog::OnCancel()
{
	EndDialog(-1);
}

BOOL CDriveDialog::OnInitDialog()
{
	CDialog::OnInitDialog();
	SetWindowText(CurLang->selectdrive);
	SetDlgItemText(IDOK, CurLang->ok);
	SetDlgItemText(IDCANCEL, CurLang->cancel);

	auto list = (CListCtrl*)GetDlgItem(IDC_DRIVE_LIST);
	if (!list) { EndDialog(-1); return FALSE; }
	int size = SM_ScaleForDpi(32, SM_GetWindowDpi(m_hWnd));
	// The list control owns the image list (no LVS_SHAREIMAGELISTS).
	HIMAGELIST images = ImageList_Create(size, size, ILC_COLOR32 | ILC_MASK, 0, 26);
	// Populate index 0 before inserting any rows. Shell lookups can take
	// time or return only a display name, especially on network drives.
	int fallback = I_IMAGENONE;
	SHSTOCKICONINFO stock{};
	stock.cbSize = sizeof(stock);
	if (images && SUCCEEDED(SHGetStockIconInfo(SIID_DRIVEFIXED, SHGSI_ICON | SHGSI_LARGEICON, &stock))) {
		int image = ImageList_AddIcon(images, stock.hIcon);
		if (image >= 0) fallback = image;
		DestroyIcon(stock.hIcon);
	}
	ListView_SetImageList(list->m_hWnd, images, LVSIL_NORMAL);

	DWORD drives = GetLogicalDrives();
	for (int i = 0; i < 26; ++i) {
		if (!(drives & (1u << i))) continue;
		auto drive = std::make_shared<DriveLookup>();
		drive->path[0] = (wchar_t)(L'A' + i);
		int row = list->InsertItem(list->GetItemCount(), drive->path, fallback);
		if (row < 0) continue;
		list->SetItemData(row, i);
		auto context = new std::shared_ptr<DriveLookup>(drive);
		if (QueueUserWorkItem(LoadDriveInfo, context, WT_EXECUTELONGFUNCTION))
			lookups[i] = drive;
		else
			delete context;
	}
	SetTimer(1, 100, nullptr);
	return TRUE;
}

void CDriveDialog::OnTimer(UINT_PTR id)
{
	if (id != 1) { CDialog::OnTimer(id); return; }
	auto list = (CListCtrl*)GetDlgItem(IDC_DRIVE_LIST);
	bool pending = false;
	for (int row = 0; row < list->GetItemCount(); ++row) {
		int i = GetDriveIndex(list, row);
		if (i < 0 || !lookups[i]) continue;
		auto& drive = *lookups[i];
		if (!InterlockedCompareExchange(&drive.ready, 0, 0)) { pending = true; continue; }
		auto images = ListView_GetImageList(list->m_hWnd, LVSIL_NORMAL);
		if (images && drive.info.hIcon) {
			int icon = ImageList_AddIcon(images, drive.info.hIcon);
			if (icon >= 0) list->SetItem(row, 0, LVIF_IMAGE, nullptr, icon, 0, 0, 0);
		}
		if (drive.info.szDisplayName[0]) list->SetItemText(row, 0, drive.info.szDisplayName);
		list->RedrawItems(row, row);
		lookups[i].reset();
	}
	if (!pending) KillTimer(id);
}
