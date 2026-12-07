// OScopeAxisScale.cpp: 구현 파일
//

#include "stdafx.h"
#include "UwbMonitor.h"
#include "OScopeAxisScale.h"
#include "afxdialogex.h"


#include "UwbMonitorDlg.h"

// OScopeAxisScale 대화 상자

IMPLEMENT_DYNAMIC(OScopeAxisScale, CDialog)

OScopeAxisScale::OScopeAxisScale(CWnd* pParent /*=nullptr*/)
	: CDialog(IDD_OScopeAxisScale, pParent)
{
	CUwbMonitorDlg *pUwbMonDlg = (CUwbMonitorDlg*)pParent;
	pRtGraph = pUwbMonDlg->_rtGraph;
}

OScopeAxisScale::~OScopeAxisScale()
{
}

void OScopeAxisScale::DoDataExchange(CDataExchange* pDX)
{
	CDialog::DoDataExchange(pDX);
	DDX_Control(pDX, IDC_EDIT_X_SPEED, mXspeed);
	DDX_Control(pDX, IDC_EDIT_Y_RANGE_E, mYrangeE);
	DDX_Control(pDX, IDC_EDIT_Y_RANGE_S, mYrangeS);
	DDX_Control(pDX, IDC_EDIT_Y_GREED, mYGridNum);
}


BEGIN_MESSAGE_MAP(OScopeAxisScale, CDialog)
	ON_BN_CLICKED(IDOK, &OScopeAxisScale::OnBnClickedOk)
END_MESSAGE_MAP()


// OScopeAxisScale 메시지 처리기


BOOL OScopeAxisScale::OnInitDialog()
{
	CDialog::OnInitDialog();
	CString str;
	// TODO:  여기에 추가 초기화 작업을 추가합니다.
	double lowlimint, highlimit;
	pRtGraph->GetRange(lowlimint, highlimit);
	str.Format("%d", pRtGraph->m_nShiftPixels);
	mXspeed.SetWindowText(str);
	str.Format("%.2f", lowlimint);
	mYrangeS.SetWindowText(str);
	str.Format("%.2f", highlimit);
	mYrangeE.SetWindowText(str);


	int YGridGap = int((highlimit - lowlimint) / (pRtGraph->m_nYGrids + 1));
	str.Format("%d", YGridGap);
	mYGridNum.SetWindowText(str);
	return TRUE;  // return TRUE unless you set the focus to a control
				  // 예외: OCX 속성 페이지는 FALSE를 반환해야 합니다.
}


void OScopeAxisScale::OnBnClickedOk()
{
	// TODO: 여기에 컨트롤 알림 처리기 코드를 추가합니다.
	CString str;
	int xspeed;
	double ys, ye;
	mYGridNum.GetWindowText(str);
	int YGridGap = strtol(str, NULL, 10);

	mXspeed.GetWindowTextA(str);
	xspeed = strtol(str, NULL, 10);
	mYrangeS.GetWindowTextA(str);
	ys = strtod(str, NULL);
	mYrangeE.GetWindowTextA(str);
	ye = strtod(str, NULL);
	pRtGraph->m_nShiftPixels = xspeed;

	if((ye - ys) <=0)
		pRtGraph->m_nYGrids = 1;
	else
		pRtGraph->m_nYGrids = int((ye - ys) / YGridGap - 1);

	for(int i=0; i< pRtGraph->GetTrendsNum();i++)
		pRtGraph->SetRange(ys, ye, i);
	

	CDialog::OnOK();
}
