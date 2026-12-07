#include "stdafx.h"
#include <assert.h>
#include <Mmsystem.h>
#include <stdlib.h>
#include "MultimediaTimer.h"
#include "UwbMonitor.h"
#include "UwbMonitorDlg.h"
#include "DlgConnection.h"
#include "DlgShortkey.h"
#include "DlgConfiguration.h"
#include "AppIni.h"
#include "escape_seq.h"
#include "ascii_str.h"
#include "Common.h"
#include "etc.h"
#include "OScopeAxisScale.h"

#include "cv.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

#define GRAPH_ITUNE_NUM	3

CCommPort *g_comm = NULL;

CUwbMonitorDlg::CUwbMonitorDlg(CWnd* pParent /*=NULL*/)
	: CDialog(CUwbMonitorDlg::IDD, pParent)
{
	m_hIcon = AfxGetApp()->LoadIcon(IDR_MAINFRAME);
	_dlgShortkey = NULL;

	_connectPrev = -1;
	_commThread = NULL;
}

CUwbMonitorDlg::~CUwbMonitorDlg()
{
	if (_commThread) {
		delete _commThread;
	}
	if (g_comm) {
		g_comm->Close ();
		delete g_comm;
	}
	if (_dlgShortkey) {
		delete _dlgShortkey;
	}
}

void CUwbMonitorDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialog::DoDataExchange(pDX);
	DDX_Control(pDX, IDC_EDIT_INPUT, _editInput);
	DDX_Control(pDX, IDC_EDIT_MESSAGE_LOG, _editMessage);
	DDX_Control(pDX, IDC_STATIC_HOMEPAGE, _staticHomepage);
}

BEGIN_MESSAGE_MAP(CUwbMonitorDlg, CDialog)
	ON_WM_PAINT()
	ON_WM_TIMER()
	ON_WM_DESTROY()
	ON_WM_QUERYDRAGICON()
	ON_NOTIFY(UDN_DELTAPOS, IDC_SPIN_SEND, &CUwbMonitorDlg::OnDeltaposSpinSend)
	ON_BN_CLICKED(IDOK, &CUwbMonitorDlg::OnBnClickedOk)
	ON_BN_CLICKED(IDCANCEL, &CUwbMonitorDlg::OnBnClickedCancel)
	ON_BN_CLICKED(IDC_BUTTON_SHORTKEY, &CUwbMonitorDlg::OnBnClickedButtonShortkey)
	ON_BN_CLICKED(IDC_BUTTON_CONFIGURATION, &CUwbMonitorDlg::OnBnClickedButtonConfiguration)
	ON_BN_CLICKED(IDC_BUTTON_CONNECT_CLOSE, &CUwbMonitorDlg::OnBnClickedButtonConnectClose)
	ON_BN_CLICKED(IDC_BUTTON_SAVE, &CUwbMonitorDlg::OnBnClickedButtonSave)
	ON_BN_CLICKED(IDC_BUTTON_CLEAR, &CUwbMonitorDlg::OnBnClickedButtonClear)
	ON_BN_CLICKED(IDC_BUTTON_SEND, &CUwbMonitorDlg::OnBnClickedButtonSend)
	ON_BN_CLICKED(IDC_RADIO_MESSAGE_HEX, &CUwbMonitorDlg::OnBnClickedRadioMessageHex)
	ON_BN_CLICKED(IDC_RADIO_RECORD_ASCII, &CUwbMonitorDlg::OnBnClickedRadioRecordAscii)
	ON_BN_CLICKED(IDC_RADIO_INPUT_HEX, &CUwbMonitorDlg::OnBnClickedRadioInputHex)
	ON_BN_CLICKED(IDC_RADIO_INPUT_ASCII, &CUwbMonitorDlg::OnBnClickedRadioInputAscii)
	ON_BN_CLICKED(IDC_CHECK_DISPLAY_SEND, &CUwbMonitorDlg::OnBnClickedCheckDisplaySend)
	ON_BN_CLICKED(IDC_CHECK_DISPLAY_RECV, &CUwbMonitorDlg::OnBnClickedCheckDisplayRecv)
	ON_WM_SIZING()
	ON_WM_SIZE()
	ON_WM_CONTEXTMENU()
	ON_WM_RBUTTONUP()
	ON_UPDATE_COMMAND_UI(ID_OSCILOSCOPE_XSCALE, &CUwbMonitorDlg::OnUpdateOsciloscopeXscale)
	ON_UPDATE_COMMAND_UI(ID_OSCILOSCOPE_YSCALE, &CUwbMonitorDlg::OnUpdateOsciloscopeYscale)
END_MESSAGE_MAP()


void CUwbMonitorDlg::DlgInScreen ()
{
	RECT rect;
	GetWindowRect (&rect);

	int cxscreen = GetSystemMetrics(SM_CXVIRTUALSCREEN) - (rect.right - rect.left) - 1;
	int cyscreen = GetSystemMetrics(SM_CYVIRTUALSCREEN) - (rect.bottom - rect.top) - 1;

	if (g_ini.mainWndSx < 0) g_ini.mainWndSx = 0;
	if (g_ini.mainWndSx > cxscreen) g_ini.mainWndSx = cxscreen;

	if (g_ini.mainWndSy < 0) g_ini.mainWndSy = 0;
	if (g_ini.mainWndSy > cyscreen) g_ini.mainWndSy = cyscreen;
}

BOOL CUwbMonitorDlg::OnInitDialog()
{
	CDialog::OnInitDialog();

	// Set the icon for this dialog.  The framework does this automatically
	//  when the application's main window is not a dialog
	SetIcon(m_hIcon, TRUE);			// Set big icon
	SetIcon(m_hIcon, FALSE);		// Set small icon

	// TODO: Add extra initialization here
	SetWindowPos (NULL, g_ini.mainWndSx, g_ini.mainWndSy, g_ini.mainWndDx, g_ini.mainWndDy, SWP_NOZORDER);
	DlgInScreen ();

	// 쇼트키 대화상자 생성
	_dlgShortkey = new CDlgShortkey (this);
	_dlgShortkey->Create (IDD_DIALOG_SHORTKEY);
	_dlgShortkey->ShowWindow (g_ini.options.SHOW_SHORTKEY_DLG ? SW_SHOW : SW_HIDE);

	// 모뎀 정보를 표시할 대화상자 생성 (Serial Connection 에서만 표시된다)
	_dlgModem.Create (IDD_DIALOG_MODEM, this);
	_dlgModem.SetWindowPos (NULL, 150, 7, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
	_dlgModem.ShowWindow (SW_HIDE);

	// UDP 정보를 표시할 대화상자 생성 (UDP Connection 에서만 표시된다)
	_dlgUdp.Create (IDD_DIALOG_UDP, this);
	_dlgUdp.SetWindowPos (NULL, 150, 7, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
	_dlgUdp.ShowWindow (SW_HIDE);

	// 메시지 입력 박스와 표시 박스의 폰트 변경
	_fontFixedsys.CreatePointFont(120,"Fixedsys");   
	_editMessage.SetFont(&_fontFixedsys);
	_editInput.SetFont(&_fontFixedsys);

	// 버젼 정보와 홈페이지 하이퍼링크 표시

	_staticHomepage.SetURL("mailto:innobase@lginnotek.com");
	_staticHomepage.SetToolTipText("LG 이노텍 RF 모듈 개발팀");
	//_staticHomepage.SetLinkCursor(::LoadCursor(0, MAKEINTRESOURCE(IDC_HAND)));

	// 대화상자 컨트롤 초기화
	_editMessage.SetWindowText ("");
	_editMessage.SetMaxLines (g_ini.bufferLines);

	SetDlgItemText (IDC_BUTTON_CONNECT_CLOSE, "Connect");

	CheckDlgButton (IDC_CHECK_DISPLAY_SEND,		(g_ini.options.MESSAGE_DISPLAY_SEND)? BST_CHECKED : BST_UNCHECKED);
	CheckDlgButton (IDC_CHECK_DISPLAY_RECV,		(g_ini.options.MESSAGE_DISPLAY_RECV)? BST_CHECKED : BST_UNCHECKED);
	CheckDlgButton (IDC_RADIO_MESSAGE_HEX,      (g_ini.options.MESSAGE_DISPLAY_HEX) ? BST_CHECKED : BST_UNCHECKED);
	CheckDlgButton (IDC_RADIO_RECORD_ASCII,    !(g_ini.options.MESSAGE_DISPLAY_HEX) ? BST_CHECKED : BST_UNCHECKED);
	CheckDlgButton (IDC_RADIO_INPUT_HEX,        (g_ini.options.INPUT_SHOW_HEX)		? BST_CHECKED : BST_UNCHECKED);
	CheckDlgButton (IDC_RADIO_INPUT_ASCII,     !(g_ini.options.INPUT_SHOW_HEX)		? BST_CHECKED : BST_UNCHECKED);

	// 처음 Edit박스에 문자열을 삽입할 때는 Escape sequence string으로 한다.
	_editInput._hexa = false;

	SetDlgItemText (IDC_EDIT_INPUT,  g_ini.input);
	SetDlgItemText (IDC_EDIT_PREFIX, g_ini.prefix);
	SetDlgItemText (IDC_EDIT_SUFFIX, g_ini.suffix);

	EnableWindowItem (FALSE);

	// 여기서 Escape sequence string 혹은 Hexadecimal string으로 바꾼다.
	OnBnClickedRadioInputHex();
	OnBnClickedRadioInputAscii();

	// 시작시 연결 옵션이 켜져 있다면 연결 시도
	if (g_ini.options.CONNECT_AT_STARTUP) {
		if (!OpenConnection ()) {
			DisplayCannotConnectMsg ();
		}
	}

	WordWrap ();
#if 1
	CRect rtGraph;
	GetDlgItem(IDC_STATIC_RT_GRAPH)->GetWindowRect(rtGraph);
	ScreenToClient(&rtGraph);

	_rtGraph = new COScopeCtrl(GRAPH_ITUNE_NUM);		//cos,sin,tan 3개의 그래프 예약
	_rtGraph->Create(WS_VISIBLE | WS_CHILD, rtGraph, this, IDC_STATIC_RT_GRAPH);
	_rtGraph->SetRanges(0., 100);
	_rtGraph->autofitYscale = true;
	_rtGraph->SetYUnits("Value");
	_rtGraph->SetXUnits("Time");
	_rtGraph->SetLegendLabel("Measured", 0);
	_rtGraph->SetLegendLabel("Kalman", 1);
	_rtGraph->SetLegendLabel("LPF(5)", 2);
	_rtGraph->SetPlotColor(RGB(255, 0, 0), 0);
	_rtGraph->SetPlotColor(RGB(0, 255, 0), 1);
	_rtGraph->SetPlotColor(RGB(255, 255, 0), 2);
	_rtGraph->m_nYGrids = 3;
	_rtGraph->m_nShiftPixels = 10;
	_rtGraph->InvalidateCtrl();
#endif
	
	SetTimer (1000, 33, NULL);
	//SetTimer(1001, 100, NULL);
	return TRUE;  // return TRUE  unless you set the focus to a control
}

// If you add a minimize button to your dialog, you will need the code below
//  to draw the icon.  For MFC applications using the document/view model,
//  this is automatically done for you by the framework.

void CUwbMonitorDlg::OnPaint()
{
	if (IsIconic()) {
		CPaintDC dc(this); // device context for painting

		SendMessage(WM_ICONERASEBKGND, reinterpret_cast<WPARAM>(dc.GetSafeHdc()), 0);

		// Center icon in client rectangle
		int cxIcon = GetSystemMetrics(SM_CXICON);
		int cyIcon = GetSystemMetrics(SM_CYICON);
		CRect rect;
		GetClientRect(&rect);
		int x = (rect.Width() - cxIcon + 1) / 2;
		int y = (rect.Height() - cyIcon + 1) / 2;

		// Draw the icon
		dc.DrawIcon(x, y, m_hIcon);
	}
	else {
		CDialog::OnPaint();
	}
}

// The system calls this function to obtain the cursor to display while the user drags
//  the minimized window.
HCURSOR CUwbMonitorDlg::OnQueryDragIcon()
{
	return static_cast<HCURSOR>(m_hIcon);
}

double CUwbMonitorDlg::gaussianRandom(double average, double stdev) {

	double v1, v2, s, temp;
	do {

		v1 = 2 * ((double)rand() / RAND_MAX) - 1;      // -1.0 ~ 1.0 까지의 값
		v2 = 2 * ((double)rand() / RAND_MAX) - 1;      // -1.0 ~ 1.0 까지의 값
		s = v1 * v1 + v2 * v2;
	} while (s >= 1 || s == 0);

	s = sqrt((-2 * log(s)) / s);
	temp = v1 * s;
	temp = (stdev * temp) + average;

	return temp;
}

void CUwbMonitorDlg::OnTimer(UINT_PTR nIDEvent)
{
	if (nIDEvent == 1000) {
		if (IsWindowVisible ()) {
			_editMessage.Update ();
		}

		// 현재 연결 상태: -1 - g_comm 객체가 파괴된 상태(초기화), 0 - 연결 대기 중, 1 - 연결됨
		int connect = g_comm ? (g_comm->IsConnected () ? 1 : 0) : -1;

		// 상태가 바뀔 때만 실행
		if (_connectPrev != connect) {
			SetTitle ();
			EnableWindowItem (connect > 0);
			SetDlgItemText (IDC_BUTTON_CONNECT_CLOSE, (connect >= 0) ? "Close" : "Connect");

			_dlgModem.ShowWindow (dynamic_cast<CSerialCOM *>(g_comm) ? SW_SHOW : SW_HIDE);
			_dlgUdp  .ShowWindow (dynamic_cast<CUdp *>      (g_comm) ? SW_SHOW : SW_HIDE);
			
			if (g_ini.options.PLAY_SOUND) {
				if (connect ==  1) PlaySound (MAKEINTRESOURCE(IDR_WAVE_LOGON ),  AfxGetInstanceHandle(), SND_RESOURCE | SND_ASYNC); 
				if (connect == -1) PlaySound (MAKEINTRESOURCE(IDR_WAVE_LOGOFF),  AfxGetInstanceHandle(), SND_RESOURCE | SND_ASYNC); 
			}

			// 연결이 끊어질 때
			if (_connectPrev == 1 && connect == 0) {
				// TCP 서버가 아닌 경우 그냥 연결을 종료한다.
				// TCP 서버인 경우 연결을 기다려야 하기때문에 연결을 대기한다.
				if (g_ini.options.CONNECTION_TYPE != CONNECTION_TCPS) {
					CloseConnection ();
				}
			}
			_connectPrev = connect;
		}
	}
	else if (nIDEvent == 1001) {
		double z = gaussianRandom(10, 2);//	R = pdlg->std * pdlg->std;// 0.1*0.1;   
		Kalman_Process(z);
		}
	CDialog::OnTimer(nIDEvent);
}

void CUwbMonitorDlg::EnableWindowItem (BOOL enable)
{
	GetDlgItem (IDC_BUTTON_SEND)->EnableWindow (enable);
}

void CUwbMonitorDlg::OnDestroy()
{
	CloseConnection ();

	_dlgModem.DestroyWindow ();
	_dlgUdp.DestroyWindow ();

	_dlgShortkey->DestroyWindow ();

	// 메인 윈도우의 위치와 크기 저장
	RECT rectWnd;
	GetWindowRect (&rectWnd);
	g_ini.mainWndSx = rectWnd.left;
	g_ini.mainWndSy = rectWnd.top;
	g_ini.mainWndDx = rectWnd.right - rectWnd.left;
	g_ini.mainWndDy = rectWnd.bottom - rectWnd.top;

	CDialog::OnDestroy();
}

bool CUwbMonitorDlg::OnBnClickedOkCancel()
{
	g_ini.options.MESSAGE_DISPLAY_SEND  = IsDlgButtonChecked (IDC_CHECK_DISPLAY_SEND) == BST_CHECKED;
	g_ini.options.MESSAGE_DISPLAY_RECV  = IsDlgButtonChecked (IDC_CHECK_DISPLAY_RECV) == BST_CHECKED;
	g_ini.options.MESSAGE_DISPLAY_HEX	= IsDlgButtonChecked (IDC_RADIO_MESSAGE_HEX)  == BST_CHECKED;
	g_ini.options.INPUT_SHOW_HEX		= IsDlgButtonChecked (IDC_RADIO_INPUT_HEX)    == BST_CHECKED;

	// 마지막 Edit박스의 문자열을 저장할 때는 모두 Escape sequence string으로 변환하여
	// ini 파일에 저장한다.
	if (_editInput._hexa) {
		ChangeDlgItemTextFormat (IDC_EDIT_INPUT, false);
		ChangeDlgItemTextFormat (IDC_EDIT_PREFIX, false);
		ChangeDlgItemTextFormat (IDC_EDIT_SUFFIX, false);
	}

	GetDlgItemText (IDC_EDIT_INPUT,  g_ini.input, 256);
	GetDlgItemText (IDC_EDIT_PREFIX, g_ini.prefix, 16);
	GetDlgItemText (IDC_EDIT_SUFFIX, g_ini.suffix, 16);
	g_ini.input[256] = '\0';
	g_ini.prefix[16] = '\0';
	g_ini.suffix[16] = '\0';

	g_ini.options.SHOW_SHORTKEY_DLG = !!_dlgShortkey->IsWindowVisible ();
	return true;
}

void CUwbMonitorDlg::OnBnClickedOk()
{
	OnBnClickedOkCancel();
	OnOK();
}

void CUwbMonitorDlg::OnBnClickedCancel()
{
	OnBnClickedOkCancel();
	OnCancel();
}

void CUwbMonitorDlg::WordWrap ()
{

	CRect rect;
	_editMessage.GetWindowRect (&rect);
	ScreenToClient (&rect);

	DWORD style = _editMessage.GetStyle ();
	DWORD styleEx = _editMessage.GetExStyle ();

	CString text;
	_editMessage.GetWindowText (text);

	if (g_ini.options.DISPLAY_WORD_WRAP) {
		style &= ~(WS_HSCROLL | ES_AUTOHSCROLL);
	}
	else {
		style |= (WS_HSCROLL | ES_AUTOHSCROLL);
	}

	CWnd *wnd = _editMessage.GetNextWindow (GW_HWNDPREV);
	int id = _editMessage.GetDlgCtrlID ();


	_editMessage.DestroyWindow ();
	_editMessage.Create (style, rect, this, id);
	_editMessage.ModifyStyleEx   (0, styleEx, SWP_FRAMECHANGED);
	_editMessage.SetWindowText (text);
	_editMessage.SetWindowPos(wnd, 0, 0, 0, 0, SWP_NOMOVE|SWP_NOSIZE);
	
}

void CUwbMonitorDlg::SetTitle ()
{
	int n = 0;
	char text[256 + 1];
	
	n += _snprintf (text + n, 256 - n, "UwbMonitor"); 

	if (g_comm) {
		/*
		// TCP Server일 때는 원격으로 접속한 client의 IP 주소를 보여준다.
		DWORD server_ip = 0;
		if (g_ini.options.CONNECTION_TYPE == CONNECTION_TCPS) {
			if (g_comm->IsConnected ()) {
				CTcpServer *com = dynamic_cast<CTcpServer *>(g_comm);
				server_ip = (com) ? com->GetRemoteIP () : 0;
			}
		}
		*/

		switch (g_ini.options.CONNECTION_TYPE) {
		case CONNECTION_UDP : n += _snprintf (text + n, 256 - n, " [UDP] Local IP: %s, Remote IP: %s, Port: %d", ip_addr_str(g_ini.localIpAddr),  ip_addr_str(g_ini.remoteIpAddr), (int)(WORD)g_ini.portNum); break;
		case CONNECTION_TCPS: n += _snprintf (text + n, 256 - n, " [TCP Server] Local IP: %s, Port: %d",         ip_addr_str(g_ini.localIpAddr),  (int)(WORD)g_ini.portNum); break;
		case CONNECTION_TCPC: n += _snprintf (text + n, 256 - n, " [TCP Client] Remote IP: %s, Port: %d",        ip_addr_str(g_ini.remoteIpAddr), (int)(WORD)g_ini.portNum); break;
		case CONNECTION_COM : n += _snprintf (text + n, 256 - n, " [Serial(COM)] %s, %d",                        g_ini.comPort, g_ini.comBps); break;
		}

		n += _snprintf (text + n, 256 - n, " - %s", 
			(g_comm->IsConnected ()) ? "Connected" : 
			((g_ini.options.CONNECTION_TYPE == CONNECTION_TCPS) ? "Waiting connection" : "Connecting"));
	}
	SetWindowText (text);
}

void CUwbMonitorDlg::DisplayCannotConnectMsg ()
{
	int n = 0;
	char text[256 + 1];

	if (g_ini.options.CONNECTION_TYPE == CONNECTION_TCPS) {
		n += _snprintf (text + n, 256 - n, "Cannot open ");
	}
	else {
		n += _snprintf (text + n, 256 - n, "Cannot connect to ");
	}

	switch (g_ini.options.CONNECTION_TYPE) {
	case CONNECTION_UDP : n += _snprintf (text + n, 256 - n, " [UDP] %s (%d)",         ip_addr_str(g_ini.remoteIpAddr),  (int)(WORD)g_ini.portNum); break;
	case CONNECTION_TCPS: n += _snprintf (text + n, 256 - n, " [TCP Server] %s (%d)",  ip_addr_str(GetLocalIP())      ,  (int)(WORD)g_ini.portNum); break;
	case CONNECTION_TCPC: n += _snprintf (text + n, 256 - n, " [TCP Client] %s (%d)",  ip_addr_str(g_ini.remoteIpAddr),  (int)(WORD)g_ini.portNum); break;
	case CONNECTION_COM : n += _snprintf (text + n, 256 - n, " [Serial(COM)] %s (%d)", g_ini.comPort, g_ini.comBps); break;
	}

	AfxMessageBox (text, MB_ICONEXCLAMATION|MB_OK);
}
 
int CUwbMonitorDlg::ReplaceCharCRLF (char *textchar, const char *msg, int msglen)
{
	if (g_ini.options.LINEFEED_WHEN_CR_LF) {
		int c = 0;
		for (int i=0; i<msglen; i++) {
			if ((msg[i] == '\r' && msg[i+1] != '\n') ||
				(msg[i] == '\n' && msg[i+1] != '\r')) {
				textchar[c++] = '\r'; 
				textchar[c++] = '\n'; 
			}
			else if ((msg[i] == '\r' && msg[i+1] == '\n') ||
				(msg[i] == '\n' && msg[i+1] == '\r')) {
				textchar[c++] = '\r'; 
				textchar[c++] = '\n'; 
				i++;
			}
			else {
				textchar[c++] = msg[i];
			}
		}
		return c;
	}
	else {
		memcpy (textchar, msg, msglen);
		return msglen;
	}
}

int CUwbMonitorDlg::ReplaceCharEscape (char *textchar, const char *msg, int msglen)
{
	return str2escseq (msg, msglen, textchar, msglen*5+9);
}

int CUwbMonitorDlg::ReplaceCharASCII (char *textchar, const char *msg, int msglen)
{
	int c = 0;
	for (int i=0; i<msglen; i++) {
		if ((0x00 <= msg[i] && msg[i] <= 0x1F) || msg[i] == 0x7F) {
			c += sprintf (textchar + c, "[%s]", pGetASCIIName(msg[i]));
		}
		else {
			textchar[c++] = msg[i];
		}
	}
	return c;
}

int CUwbMonitorDlg::ReplaceCharAs (char *textchar, char replace, const char *msg, int msglen)
{
	int c = 0;
	for (int i=0; i<msglen; i++) {
		// ASCII에서 표시 불가능한 문자
		if ((0x00 <= msg[i] && msg[i] <= 0x1F) || msg[i] == 0x7F) {
			textchar[c++] = replace;
		}
		else {
			textchar[c++] = msg[i];
		}
	}
	return c;
}

CString CUwbMonitorDlg::GetDisplayTime (int option)
{
	DWORD t = CMultimediaTimer::GetTime ();

    SYSTEMTIME st;
    GetSystemTime(&st);

	CString ret;
    
    printf("The system time is: %02d:%02d\n", st.wHour, st.wMinute);

	switch (option) {
	case 1: ret.Format ("[%04d/%02d/%02d]", (int)st.wYear, (int)st.wMonth, (int)st.wDay); break;
	case 2: ret.Format ("[%04d/%02d/%02d %02d:%02d:%02d]", (int)st.wYear, (int)st.wMonth, (int)st.wDay, (int)st.wHour, (int)st.wMinute, (int)st.wSecond); break;
	case 3: ret.Format ("[%02d:%02d:%02d]", (int)st.wHour, (int)st.wMinute, (int)st.wSecond); break;
	case 4: ret.Format ("[%02d:%02d:%02d.%03d]", (int)st.wHour, (int)st.wMinute, (int)st.wSecond, (int)st.wMilliseconds); break;
	case 5: ret.Format ("[%u.%03u]", (unsigned int)(t/1000), (unsigned int)(t%1000)); break;
	default: break;
	}
	return ret;
}

double* CUwbMonitorDlg::Kalman_Process(double z)
{
#if 1
#define SHIFT_TAB2_NUM		20
#define SHIFT_TAB_NUM		20
#define AVERAGE_TAB_NUM	SHIFT_TAB_NUM
#define MIN_AVERAGE_TAB_NUM	5
#define VELOCITY_TAB_NUM	5
#define ACCEL_TAB_NUM (VELOCITY_TAB_NUM-1)
	static int i, j, tabsize;
	static double   x, x_next, P, P_next, K, Q, R;
	static double a, b, u, h;
	static double average, mean;
	int mean_tab_cnt;
	static double tab[SHIFT_TAB_NUM] = { 0., };
	static double tab2[SHIFT_TAB2_NUM] = { 0., };
	static double average_tab[AVERAGE_TAB_NUM] = { 0., };
	static double velocity_tab[VELOCITY_TAB_NUM];
	static double accel_tab[ACCEL_TAB_NUM];
	double averate_accel;
	static double expected_velocity = 0;

	static double sqaretab;
	static double variance;

	static bool bFirst = true;
	double value[4];

	if (bFirst)
	{
		Q = 1.0 / 100000.0;                //Q는 예측노이즈 공분산
		R = 0.05;// *0.1;						//R은 측정노이즈 공분산
		P = z;                              //P는 예측공분산 매트릭스
		x = z;                              //x는 예측상태출력값
		tabsize = sizeof(tab) / sizeof(double);
		for (j = 0; j < AVERAGE_TAB_NUM; j++)
			tab[j] = z;
		bFirst = false;
	}

	x_next = x;// +expected_velocity;                               //x를 갱신
	P_next = P + Q;                        //다음상태 P= 현재P +  예측노이즈 공분산Q
	K = P_next / (P_next + R);       //K는 칼만게인이다.  이것은 R(측정노이즈 공분산)값과 예측노이즈가 영향준다.

	x = x_next + K * (z - x_next);    //현상태값x은 칼만게인K과  측정잡음z 및 과거상태x에 영향받는다. 
	P = (1 - K) * P_next;
	//예측공분산P는 칼만게인K과  이전상태P


#if 1		
		for (j = SHIFT_TAB_NUM - 1; j > 0; j--)
		{
			tab[j] = tab[j - 1];
		}
		tab[0] = z;

		for (j = SHIFT_TAB2_NUM - 1; j > 0; j--)
		{
			tab2[j] = tab2[j - 1];
		}
		tab2[0] = z;


		
		int interval = abs(average - z);
		int averate_tab_cnt;
		if (interval > 10)
		{
			averate_tab_cnt = MIN_AVERAGE_TAB_NUM;
			for (j = MIN_AVERAGE_TAB_NUM; j < AVERAGE_TAB_NUM; j++)
				tab[j] = z;
			mean_tab_cnt = SHIFT_TAB2_NUM;
		}
		else
		{
			averate_tab_cnt = AVERAGE_TAB_NUM;
			mean_tab_cnt = AVERAGE_TAB_NUM;
		}


		mean = 0;
		for (j = 0; j < mean_tab_cnt; j++)
			mean += tab2[j];
		mean /= mean_tab_cnt;

		average = 0;
		sqaretab = 0;
		for (j = 0; j < averate_tab_cnt; j++)
		{
			average += tab[j];
			sqaretab += (tab[j] * tab[j]);
		}
		average /= averate_tab_cnt;
		variance = (sqaretab/ averate_tab_cnt) - (average * average);


		for (j = AVERAGE_TAB_NUM - 1; j > 0; j--)
			average_tab[j] = average_tab[j - 1];
		average_tab[0] = average;

		for (j = VELOCITY_TAB_NUM - 1; j > 0; j--)
			velocity_tab[j] = velocity_tab[j - 1];
		velocity_tab[0] = tab[0] - tab[1];

		for (j = ACCEL_TAB_NUM - 1; j > 0; j--)
			accel_tab[j] = accel_tab[j - 1];
		accel_tab[0] = velocity_tab[0] - velocity_tab[1];
		averate_accel = 0;
		for (j = 0; j < ACCEL_TAB_NUM; j++)
			averate_accel += accel_tab[j];
		averate_accel /= ACCEL_TAB_NUM;
		expected_velocity = velocity_tab[0] + averate_accel;



		//R = variance;
#endif
		value[0] = z;
		value[1] = average;
		value[2] = 0;// average;
		_rtGraph->AppendPoints(value);
		return value;

#else
	//초기화
	static bool bFrist = true;
	double value[4];
	CvRandState rng;
	cvRandInit(&rng, 0, 1, -1, CV_RAND_UNI);
	int i, j, k, tabsize;
	
	static CvKalman* kalman;
	static CvMat* z_k;

	static double average;
	static double tab[5] = { 0., };
	static double average_tab[5] = { 0., };
	static double velocity_tab[4];
	static double accel_tab[3];
	double averate_accel;
	static double expected_velocity = 0;
	static double sqaretab;
	static double variance;

	static CvMat* x_k;            //상태 벡터 x_k초기화는 각위치와 각속도.
	const float F[] = { 1 , 1, 0, 1 };
	const float ZeroF[] = { 0 , 0, 0, 0 };
	tabsize = sizeof(tab) / sizeof(double);

	if (bFrist)
	{
		bFrist = false;
		kalman = cvCreateKalman(1, 1, 0);
		memcpy(kalman->measurement_matrix->data.fl, ZeroF, sizeof(ZeroF));
		memcpy(kalman->measurement_matrix->data.fl, ZeroF, sizeof(ZeroF));
		x_k = cvCreateMat(1, 1, CV_32FC1);            //상태 벡터 x_k초기화는 각위치와 각속도.
		z_k = cvCreateMat(1, 1, CV_32FC1);
		memcpy(x_k->data.fl, ZeroF, sizeof(ZeroF));
		memcpy(z_k->data.fl, ZeroF, sizeof(ZeroF));

		memcpy(kalman->transition_matrix->data.fl, F, sizeof(F));
		cvSetIdentity(kalman->measurement_matrix, cvRealScalar(1));
		cvSetIdentity(kalman->process_noise_cov, cvRealScalar(1e-3));
		cvSetIdentity(kalman->measurement_noise_cov, cvRealScalar(0.1));
		cvSetIdentity(kalman->error_cov_post, cvRealScalar(1));

		memcpy(kalman->state_post->data.fl, ZeroF, sizeof(ZeroF));

	}

	// 측정 벡터는 각도 하나뿐이다. 

	// 전이 행렬 F( k 시간단계 상태와  k+1 시간단계상태 사이의   관계규정) 

	//추가초기화
	//cvRand(&rng, kalman->state_post);                                    // 초기 상태 임의결정	   	 
	const CvMat* y_k = cvKalmanPredict(kalman, 0);             // 점 위치 예측
	x_k->data.fl[0] = (float)z - y_k->data.fl[0];
	cvMatMulAdd(kalman->measurement_matrix, x_k, z_k, z_k);

	cvKalmanCorrect(kalman, z_k);                       // 칼만 필터 상태 조절

#if 1		
	for (j = tabsize - 1; j > 0; j--)
	{
		tab[j] = tab[j - 1];
	}
	tab[0] = z;
	average = 0;
	sqaretab = 0;
	for (j = 0; j < tabsize; j++)
	{
		average += tab[j];
		sqaretab += (tab[j] * tab[j]);
	}
	average /= tabsize;
	variance = (sqaretab / tabsize) - (average * average);

	for (j = tabsize - 1; j > 0; j--)
		average_tab[j] = average_tab[j - 1];
	average_tab[0] = average;
	for (j = tabsize - 2; j > 0; j--)
		velocity_tab[j] = velocity_tab[j - 1];
	velocity_tab[0] = average_tab[0] - average_tab[1];

	for (j = tabsize - 3; j > 0; j--)
		accel_tab[j] = accel_tab[j - 1];
	accel_tab[0] = velocity_tab[0] - velocity_tab[1];
	averate_accel = 0;
	for (j = 0; j < tabsize - 2; j++)
		averate_accel += accel_tab[j];
	averate_accel /= (tabsize - 2);
	expected_velocity = velocity_tab[0] + averate_accel;



	//R = variance;
#endif


	value[0] = z;
	value[1] = y_k->data.fl[0];
	value[2] = average;
	_rtGraph->AppendPoints(value);

	return value;
	//종료처리

	//cvReleaseKalman(&kalman);
	//cvReleaseMat(&x_k);
	//cvReleaseMat(&z_k);


#endif
}


void CUwbMonitorDlg::LogMessage (const char *msg, int msgLen, bool send)
{
	int n = 0;
	char *buff = new char [msgLen*6+10];
	char KalResultBuf[32];
	double *kalmanResultBuf;
	int KalmanResultInt;
	int AverageResultInt;

	if (g_ini.options.MESSAGE_DISPLAY_HEX) {
		n = str2hexachar (msg, msgLen, buff, msgLen*5+9);
	}
	else {
		switch (g_ini.options.REPLACE_UNDISPLAY_CHAR) {
		case REPLACE_NOTUSE		: n = ReplaceCharCRLF	(buff,		msg, msgLen); break;
		case REPLACE_ESCAPE		: n = ReplaceCharEscape	(buff,		msg, msgLen); break;
		case REPLACE_ASCII		: n = ReplaceCharASCII	(buff,		msg, msgLen); break;
		case REPLACE_SPACE		: n = ReplaceCharAs		(buff, ' ', msg, msgLen); break;
		case REPLACE_UNDERSCORE	: n = ReplaceCharAs		(buff, '_', msg, msgLen); break;
		case REPLACE_PERIOD		: n = ReplaceCharAs		(buff, '.', msg, msgLen); break;
		default: assert(0); break;
		}
	}

	buff[n] = '\0';

	if (g_ini.options.DISPLAY_SENDRECV_MARK) {
		_editMessage.PrintLog (send ? ">" : "<");
	}

	if (g_ini.options.DISPLAY_SENDRECV_TIME > 0) {
		_editMessage.PrintLog (GetDisplayTime (g_ini.options.DISPLAY_SENDRECV_TIME));
	}

	_editMessage.PrintLog (buff);

	if (!send)
	{
		char *devide_ptr;
		double value[2];
#if 1
		devide_ptr = strstr((char*)buff, "D:");
		if (devide_ptr)
		{
			value[0] = strtod(devide_ptr + 2, NULL);
			kalmanResultBuf = Kalman_Process(value[0]);
			KalmanResultInt = (int)kalmanResultBuf[1];
			AverageResultInt = (int)kalmanResultBuf[2];
			sprintf(KalResultBuf, "KD:%d\tAVG:%d", KalmanResultInt, AverageResultInt);
		}
		else
			sprintf(KalResultBuf, "KD:RX_TIMEOUT\tAVG:RX_TIMEOUT");
#else
		//devide_ptr = strtok((char*)buff, "\t");
		devide_ptr = strtok((char*)buff, " ");
		while (devide_ptr != NULL)
		{
			if (!strncmp(devide_ptr, "D:", 2))
			{
				value[0] = strtod(devide_ptr + 2, NULL);
			}
			if (!strncmp(devide_ptr, "A:", 2))
			{
				value[1] = strtod(devide_ptr + 2, NULL);
			}
			devide_ptr = strtok(NULL, " ");
			//devide_ptr = strtok(NULL, "\t");
		}
		double *kalmanResultBuf;
		kalmanResultBuf = Kalman_Process(value[0]);
		int KalmanResultInt = (int)kalmanResultBuf[1];
		int AverageResultInt = (int)kalmanResultBuf[2];
		char KalResultBuf[32];
		sprintf(KalResultBuf, "KD:%d\tAVG:%d", KalmanResultInt, AverageResultInt);
#endif

		_editMessage.PrintLog(KalResultBuf);
	}
//송수신 문자열 끝에서 자동 줄바꿈 체크되어 있을 때
	if (g_ini.options.LINEEND_AUTO_CRLF) {
		if ((n < 2) || (n >= 2 && !(buff[n - 2] == '\r' && buff[n - 1] == '\n'))) {
			_editMessage.PrintLog("\r\n");
		}
	}
	delete [] buff;
}

void CUwbMonitorDlg::CloseConnection ()
{
	if (_commThread) {
		delete _commThread;
		_commThread = NULL;
	}
	if (g_comm) {
		g_comm->Close ();
		delete g_comm;
		g_comm = NULL;
	}
}

bool CUwbMonitorDlg::OpenConnection ()
{
	int timeout = 250; // ms

	CloseConnection ();

	switch (g_ini.options.CONNECTION_TYPE) {
	case CONNECTION_UDP : g_comm = new CUdp       (g_ini.localIpAddr, g_ini.remoteIpAddr,  (WORD)g_ini.portNum, timeout); break;
	case CONNECTION_TCPS: g_comm = new CTcpServer (g_ini.localIpAddr,                      (WORD)g_ini.portNum, timeout); break;
	case CONNECTION_TCPC: g_comm = new CTcpClient (                   g_ini.remoteIpAddr,  (WORD)g_ini.portNum, timeout); break;
	case CONNECTION_COM : g_comm = new CSerialCOM (g_ini.comPort,     g_ini.comBps,        (char)g_ini.comDatabits, 
		(char)g_ini.comParity, (char)g_ini.comStopbits, (eFlowControl)g_ini.comFlowcontrol, timeout); break;
	default: assert (0); break;
	}

	if (g_comm->Open ()) {
		g_comm->Connect (); 

		// 연결할 포트를 오픈 하였다면 계속 연결을 시도하거나 
		// 연결을 대기하거나 메시지 수신을 쓰레드로 수행한다.
		_commThread = new CCommThread (g_comm);
		return true;
	}
	else {
		delete g_comm;
		g_comm = NULL;
		return false;
	}
}

void CUwbMonitorDlg::OnBnClickedButtonConnectClose()
{
	if (g_comm) {
		CloseConnection ();
	}
	else {
		CDlgConnection dlg;

		int ret = dlg.DoModal ();
		if (ret == IDOK) {
			if (!OpenConnection ()) {
				DisplayCannotConnectMsg ();
			}
		}
	}
}

void CUwbMonitorDlg::OnBnClickedButtonShortkey()
{
	_dlgShortkey->ShowWindow (_dlgShortkey->IsWindowVisible () ? SW_HIDE : SW_SHOW);
	g_ini.options.SHOW_SHORTKEY_DLG = _dlgShortkey->IsWindowVisible () ? 1 : 0;
}

void CUwbMonitorDlg::OnBnClickedButtonConfiguration()
{
	CDlgConfiguration dlg;
	
	if (dlg.DoModal () == IDOK) {
		_editMessage.SetMaxLines (g_ini.bufferLines);
		WordWrap ();
	}
}

void CUwbMonitorDlg::OnBnClickedButtonSave()
{
	char szFilter[] = "Text file (*.txt)|*.m|All Files (*.*)|*.*||";
	CFileDialog dlg(FALSE, "txt", "log.txt", OFN_HIDEREADONLY|OFN_OVERWRITEPROMPT|OFN_PATHMUSTEXIST, szFilter, this);
	
	if(IDOK == dlg.DoModal()) {
		CString contents;
		_editMessage.GetWindowText (contents);

		CString strPathName = dlg.GetPathName();
		FILE *fp = fopen ((LPCSTR)strPathName, "wb");
		if (fp) {
			fwrite ((LPCSTR)contents, 1, contents.GetLength (), fp);

			fclose (fp);
		}
	}
}

void CUwbMonitorDlg::OnBnClickedButtonClear()
{
	_editMessage.SetWindowText ("");
}

int CUwbMonitorDlg::GetDlgItemStr (int nIDEdit, char *str, int maxStr)
{
	CString buff;
	GetDlgItemText (nIDEdit, buff);

	if (_editInput._hexa) {
		return hexachar2str ((LPCSTR)buff, str, maxStr);
	}
	else {
		return escseq2str ((LPCSTR)buff, str, maxStr);
	}
}

void CUwbMonitorDlg::SendMessageSerial (char *msg, int len)
{
	if (g_ini.options.MESSAGE_DISPLAY_SEND) {
		LogMessage ((LPCSTR)msg, len, true);
	}

	if (g_comm && g_comm->IsConnected ()) {
		g_comm->Send (msg, len);
	}
}

void CUwbMonitorDlg::OnBnClickedButtonSend()
{
	char send[1024+1];
	int nSend = GetDlgItemStr (IDC_EDIT_INPUT, send, 1024);

	if (nSend > 0) {
		char prefix[16+1];
		char suffix[16+1];
		int nPrefix = GetDlgItemStr (IDC_EDIT_PREFIX, prefix, 16);
		int nSuffix = GetDlgItemStr (IDC_EDIT_SUFFIX, suffix, 16);

		int n = 0;
		char *all = new char [nPrefix + nSend + nSuffix + 1];

		memcpy (all + n, prefix, nPrefix);	n += nPrefix;
		memcpy (all + n, send,   nSend);	n += nSend;
		memcpy (all + n, suffix, nSuffix);	n += nSuffix;
		all[n] = '\0';

		SendMessageSerial (all, n);

		delete [] all;

		// HEXA로 표시되어 있다면 ASCII로 바꾸어 읽는다.
		if (_editInput._hexa) {
			ChangeDlgItemTextFormat (IDC_EDIT_INPUT, false);
		}

		// 읽어서 스크롤 텍스트에 저장한다.
		CString input;
		GetDlgItemText (IDC_EDIT_INPUT, input);

		_editInput.AddScrollText((LPCSTR)input);
		_editInput.SetWindowText ("");

	}
	_editInput.SetFocus ();
}

void CUwbMonitorDlg::OnBnClickedRadioMessageHex()
{
	g_ini.options.MESSAGE_DISPLAY_HEX = IsDlgButtonChecked (IDC_RADIO_MESSAGE_HEX)  == BST_CHECKED;
}

void CUwbMonitorDlg::OnBnClickedRadioRecordAscii()
{
	g_ini.options.MESSAGE_DISPLAY_HEX = IsDlgButtonChecked (IDC_RADIO_RECORD_ASCII)  != BST_CHECKED;
}

void CUwbMonitorDlg::ChangeDlgItemTextFormat (int nIDEdit, bool hexa)
{
	CString buff;
	GetDlgItemText (nIDEdit, buff);

	if (hexa) {
		char *hexachar = new char [3*buff.GetLength () + 10];
		int n = escseq2hexachar ((LPCSTR)buff, hexachar, 3*buff.GetLength () + 9);
		hexachar[n] = '\0';

		SetDlgItemText (nIDEdit, hexachar);
		delete [] hexachar;
	}
	else {
		char *escseq = new char [2*buff.GetLength () + 10];
		int n = hexachar2escseq ((LPCSTR)buff, escseq, 2*buff.GetLength () + 9);
		escseq[n] = '\0';

		SetDlgItemText (nIDEdit, escseq);
		delete [] escseq;
	}
}

void CUwbMonitorDlg::OnBnClickedRadioInput()
{
	g_ini.options.INPUT_SHOW_HEX = IsDlgButtonChecked (IDC_RADIO_INPUT_HEX) == BST_CHECKED;

	bool inputHexa = g_ini.options.INPUT_SHOW_HEX ? true : false;

	if (_editInput._hexa != inputHexa) {
		ChangeDlgItemTextFormat (IDC_EDIT_INPUT,  inputHexa);
		ChangeDlgItemTextFormat (IDC_EDIT_PREFIX, inputHexa);
		ChangeDlgItemTextFormat (IDC_EDIT_SUFFIX, inputHexa);

		_editInput._hexa = inputHexa;
	}

	_editInput.SetFocus ();
}

void CUwbMonitorDlg::OnBnClickedRadioInputHex()   { OnBnClickedRadioInput(); }
void CUwbMonitorDlg::OnBnClickedRadioInputAscii() { OnBnClickedRadioInput(); }

void CUwbMonitorDlg::OnDeltaposSpinSend(NMHDR *pNMHDR, LRESULT *pResult)
{
	LPNMUPDOWN pNMUpDown = reinterpret_cast<LPNMUPDOWN>(pNMHDR);

	// TODO: Add your control notification handler code here
	if (pNMUpDown->iDelta > 0) _editInput.KeyDown ();
	else                       _editInput.KeyUp ();

	*pResult = 0;
}

void CUwbMonitorDlg::OnBnClickedCheckDisplaySend()
{
	g_ini.options.MESSAGE_DISPLAY_SEND = IsDlgButtonChecked (IDC_CHECK_DISPLAY_SEND) == BST_CHECKED;
}

void CUwbMonitorDlg::OnBnClickedCheckDisplayRecv()
{
	g_ini.options.MESSAGE_DISPLAY_RECV = IsDlgButtonChecked (IDC_CHECK_DISPLAY_RECV) == BST_CHECKED;
}

void CUwbMonitorDlg::OnSizing(UINT fwSide, LPRECT pRect)
{
	// 여기다 크기 제한하는 코드 추가함
	if (pRect->right - pRect->left < 700) pRect->right = pRect->left + 700;
	if (pRect->bottom - pRect->top < 500) pRect->bottom = pRect->top + 500;

	CDialog::OnSizing(fwSide, pRect);

	// TODO: Add your message handler code here
}

void CUwbMonitorDlg::OnSize(UINT nType, int cx, int cy)
{
	CDialog::OnSize(nType, cx, cy);

	// TODO: Add your message handler code here
	if (GetDlgItem(IDC_EDIT_MESSAGE_LOG) == NULL){
		// 대화상자의 아이템들이 생성되기 전이다.
		return;
	}
	if (GetDlgItem(IDC_STATIC_RT_GRAPH) == NULL) {
		// 대화상자의 아이템들이 생성되기 전이다.
		return;
	}
	//if (_dlgModem.m_hWnd) _dlgModem.SetWindowPos (NULL, cx-700+150, 7, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
	//if (_dlgUdp  .m_hWnd) _dlgUdp  .SetWindowPos (NULL, cx-700+150, 7, 0, 0, SWP_NOSIZE | SWP_NOZORDER);

	// 좌우 정렬
	GetDlgItem(IDC_EDIT_MESSAGE_LOG)->SetWindowPos(NULL, 11, cy - 230, cx - 22, 46, SWP_NOZORDER | SWP_NOREDRAW);

	GetDlgItem(IDC_STATIC_RT_GRAPH)->SetWindowPos(NULL, 11, 42, cx - 22, cy - 280, SWP_NOZORDER | SWP_NOREDRAW);
	if(_rtGraph)
		_rtGraph->SetWindowPos(NULL, 12, 43, cx - 23, cy - 281, SWP_NOZORDER | SWP_NOREDRAW);

	// 왼쪽 정렬
	GetDlgItem(IDC_STATIC1			 )->SetWindowPos (NULL,  22, cy-166, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOREDRAW);
	GetDlgItem(IDC_RADIO_MESSAGE_HEX )->SetWindowPos (NULL, 123, cy-168, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOREDRAW);
	GetDlgItem(IDC_RADIO_RECORD_ASCII)->SetWindowPos (NULL, 168, cy-168, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOREDRAW);
	GetDlgItem(IDC_CHECK_DISPLAY_SEND)->SetWindowPos (NULL, 244, cy-168, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOREDRAW);
	GetDlgItem(IDC_CHECK_DISPLAY_RECV)->SetWindowPos (NULL, 363, cy-168, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOREDRAW);

	// 오른쪽 정렬
	GetDlgItem(IDC_BUTTON_SAVE		)->SetWindowPos (NULL, cx-180, cy-171, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOREDRAW);
	GetDlgItem(IDC_BUTTON_CLEAR		)->SetWindowPos (NULL, cx -89, cy-171, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOREDRAW);

	// 좌우 정렬
	GetDlgItem(IDC_STATIC2			)->SetWindowPos (NULL, 11    , cy-140, cx- 22, 85, SWP_NOZORDER | SWP_NOREDRAW);		
	GetDlgItem(IDC_EDIT_INPUT		)->SetWindowPos (NULL, 22    , cy-120, cx-130, 23, SWP_NOZORDER | SWP_NOREDRAW);		
	GetDlgItem(IDC_SPIN_SEND		)->SetWindowPos (NULL, cx-108, cy-120, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOREDRAW);
	GetDlgItem(IDC_BUTTON_SEND		)->SetWindowPos (NULL, cx- 88, cy-120, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOREDRAW);

	// 왼쪽 정렬
	GetDlgItem(IDC_STATIC3			)->SetWindowPos (NULL,  22, cy-85, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOREDRAW);
	GetDlgItem(IDC_RADIO_INPUT_HEX	)->SetWindowPos (NULL, 124, cy-86, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOREDRAW);
	GetDlgItem(IDC_RADIO_INPUT_ASCII)->SetWindowPos (NULL, 167, cy-86, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOREDRAW);
	
	// 오른쪽 정렬
	GetDlgItem(IDC_STATIC4			)->SetWindowPos (NULL, cx-340, cy-85, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOREDRAW);
	GetDlgItem(IDC_EDIT_PREFIX		)->SetWindowPos (NULL, cx-230, cy-89, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOREDRAW);
	GetDlgItem(IDC_STATIC5			)->SetWindowPos (NULL, cx-160, cy-85, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOREDRAW);
	GetDlgItem(IDC_EDIT_SUFFIX		)->SetWindowPos (NULL, cx- 89, cy-89, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOREDRAW);

	// 왼쪽 정렬
	//GetDlgItem(IDC_STATIC_VERSION	)->SetWindowPos (NULL, 11, cy-45, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOREDRAW);
	GetDlgItem(IDC_STATIC_HOMEPAGE	)->SetWindowPos (NULL, 11, cy-25, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOREDRAW);

	// 오른쪽 정렬
	GetDlgItem(IDC_BUTTON_SHORTKEY		)->SetWindowPos (NULL, 330, cy-33, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOREDRAW);
	GetDlgItem(IDC_BUTTON_CONFIGURATION	)->SetWindowPos (NULL, 430, cy-33, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOREDRAW);
	GetDlgItem(IDCANCEL					)->ShowWindow   (SW_HIDE);
	GetDlgItem(IDOK						)->SetWindowPos (NULL, cx-89, cy-33, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOREDRAW);
	InvalidateRect (NULL, TRUE);
}


void CUwbMonitorDlg::OnContextMenu(CWnd* pWnd, CPoint point)
{
	// TODO: 여기에 메시지 처리기 코드를 추가합니다.
	CRect rt;  // 픽쳐 컨트롤의 사각형 영역 조사

	((CStatic*)GetDlgItem(IDC_STATIC_RT_GRAPH))->GetWindowRect(&rt);

	//ScreenToClient(&rt);
	   
	if (rt.PtInRect(point)) // 픽쳐 컨트롤의 사각형 영역에 마우스 클릭 좌표(point) 가 있으면...TRUE

	{
		CMenu mnuPopupSubmit;
		mnuPopupSubmit.LoadMenu(IDR_CONTEXT_MENU);
		CMenu *p_sub_menu = mnuPopupSubmit.GetSubMenu(0);

		CPoint pos;
		GetCursorPos(&pos);

		// 마우스 커서가 위치한 곳에 팝업메뉴를 출력한다.
		p_sub_menu->TrackPopupMenu(TPM_LEFTALIGN | TPM_RIGHTBUTTON, pos.x, pos.y, this);

	}
}




void CUwbMonitorDlg::OnUpdateOsciloscopeXscale(CCmdUI *pCmdUI)
{
	// TODO: 여기에 명령 업데이트 UI 처리기 코드를 추가합니다.
	OScopeAxisScale dlg(this);
	dlg.DoModal();
}


void CUwbMonitorDlg::OnUpdateOsciloscopeYscale(CCmdUI *pCmdUI)
{
	// TODO: 여기에 명령 업데이트 UI 처리기 코드를 추가합니다.
}
