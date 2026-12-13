
#ifndef DRIVEDIALOG_H
#define DRIVEDIALOG_H

#pragma push_macro("bool")
#undef bool
#include <memory>
#pragma pop_macro("bool")

struct DriveLookup;

class CDriveDialog : public CDialog {
public:
	CDriveDialog(CWnd* pParent = NULL);

	//{{AFX_VIRTUAL(CDriveDialog)
	virtual void OnOK();
	virtual void OnCancel();
	//}}AFX_VIRTUAL

protected:
	//{{AFX_MSG(CDriveDialog)
	afx_msg BOOL OnInitDialog();
	afx_msg void OnDriveDblClk(NMHDR *pNotifyStruct, LRESULT *result);
	//}}AFX_MSG
	DECLARE_MESSAGE_MAP()

	afx_msg void OnTimer(UINT_PTR id);
	std::shared_ptr<DriveLookup> lookups[26];
};

#endif
