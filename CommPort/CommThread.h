#pragma once 
#include "Udp.h"
#include "LockBlock.h"
#include "TcpServer.h"
#include "TcpClient.h"
#include "SerialCOM.h"

class CUwbMonitorDlg;

class CCommThread
{
public:
	CCommThread (CCommPort *comm);
	virtual ~CCommThread ();

private:
	bool RecvMessage ();
	int ThreadFunc ();

	CLock _lock;
	CCommPort *_comm;
	char *_recvBuff;
	char *_recvBuffTemp;

	bool _recvCheck;
	bool _stopRequest;
	CWinThread *_pThread;
	CUwbMonitorDlg *_mainDlg;

	friend UINT _ThreadFunc (LPVOID pParam);
};
	
