#pragma once

#ifndef __AFXWIN_H__
	#error "include 'stdafx.h' before including this file for PCH"
#endif

#include "resource.h"


class CUwbMonitorApp : public CWinAppEx
{
public:
	CUwbMonitorApp();

	virtual BOOL InitInstance();

	DECLARE_MESSAGE_MAP()
};

extern CUwbMonitorApp theApp;