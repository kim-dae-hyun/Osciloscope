#pragma once
#include "OScopeCtrl.h"

// OScopeAxisScale 대화 상자

class OScopeAxisScale : public CDialog
{
	DECLARE_DYNAMIC(OScopeAxisScale)

public:
	OScopeAxisScale(CWnd* pParent = nullptr);   // 표준 생성자입니다.
	virtual ~OScopeAxisScale();

// 대화 상자 데이터입니다.
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_OScopeAxisScale };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV 지원입니다.

	DECLARE_MESSAGE_MAP()
public:
	CEdit mXspeed;
	CEdit mYrangeS;
	CEdit mYrangeE;
	COScopeCtrl *pRtGraph;
	virtual BOOL OnInitDialog();
	afx_msg void OnBnClickedOk();
	CEdit mYGridNum;
};
