#include "pch.h"
#include "CMainApp.h"
#include "CGameManager.h"
#include "Packet.h"

USING(Client)
USING(Engine)

HWND		g_hWnd;
HINSTANCE	g_hInst;

static const WCHAR* szWindowClass = L"DNF_Client";

LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
	switch (message)
	{
	case WM_KEYDOWN:
		if (wParam == VK_ESCAPE)
		{
			DestroyWindow(hWnd);
			return 0;
		}
		break;
	case WM_DESTROY:
		PostQuitMessage(0);
		return 0;
	}
	return DefWindowProc(hWnd, message, wParam, lParam);
}

/* 접속 입력창 : 게임 창을 만들기 전에 서버 IP와 포트를 받음 */
struct CONNECT_INPUT
{
	char		szIP[64]{};
	uint16_t	iPort{ 0 };
	bool		isConfirmed{ false };	/* false = 창을 닫음 (게임을 켜지 않음) */
};

static const int ID_EDIT_IP		= 101;
static const int ID_EDIT_PORT	= 102;

static LRESULT CALLBACK ConnectWndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
	if (message == WM_NCCREATE)
		SetWindowLongPtrW(hWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lParam)->lpCreateParams));

	if (message == WM_COMMAND && LOWORD(wParam) == IDCANCEL)	/* ESC */
	{
		DestroyWindow(hWnd);
		return 0;
	}

	if (message == WM_COMMAND && LOWORD(wParam) == IDOK)		/* 접속 버튼, Enter */
	{
		CONNECT_INPUT* pInput = reinterpret_cast<CONNECT_INPUT*>(GetWindowLongPtrW(hWnd, GWLP_USERDATA));
		GetDlgItemTextA(hWnd, ID_EDIT_IP, pInput->szIP, sizeof(pInput->szIP));
		const UINT iPort = GetDlgItemInt(hWnd, ID_EDIT_PORT, nullptr, FALSE);

		IN_ADDR tAddr{};
		if (inet_pton(AF_INET, pInput->szIP, &tAddr) != 1 || iPort == 0 || iPort > 65535)
		{
			MessageBoxW(hWnd, L"IP는 숫자 4개(예: 127.0.0.1), 포트는 1 ~ 65535로 입력하세요.", L"입력 확인", MB_OK | MB_ICONWARNING);
			return 0;
		}

		pInput->iPort = static_cast<uint16_t>(iPort);
		pInput->isConfirmed = true;
		DestroyWindow(hWnd);
		return 0;
	}

	return DefWindowProcW(hWnd, message, wParam, lParam);
}

static CONNECT_INPUT Show_ConnectWindow(HINSTANCE hInstance)
{
	CONNECT_INPUT tInput{};

	WNDCLASSW tClass{};
	tClass.lpfnWndProc = ConnectWndProc;
	tClass.hInstance = hInstance;
	tClass.hCursor = LoadCursor(nullptr, IDC_ARROW);
	tClass.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
	tClass.lpszClassName = L"DNF_Connect";
	RegisterClassW(&tClass);

	RECT rc = { 0, 0, 280, 130 };
	const DWORD dwStyle = WS_CAPTION | WS_SYSMENU;
	AdjustWindowRect(&rc, dwStyle, FALSE);
	const int iSizeX = rc.right - rc.left;
	const int iSizeY = rc.bottom - rc.top;

	HWND hWnd = CreateWindowExW(WS_EX_CONTROLPARENT, tClass.lpszClassName, L"서버 접속", dwStyle,
		(GetSystemMetrics(SM_CXSCREEN) - iSizeX) / 2, (GetSystemMetrics(SM_CYSCREEN) - iSizeY) / 2, iSizeX, iSizeY,
		nullptr, nullptr, hInstance, &tInput);
	if (!hWnd)
		return tInput;

	auto Add_Control = [&](const WCHAR* szClass, const WCHAR* szText, DWORD dwAddStyle, int iX, int iY, int iW, int iH, int iID)
	{
		HWND hControl = CreateWindowW(szClass, szText, WS_CHILD | WS_VISIBLE | dwAddStyle, iX, iY, iW, iH,
			hWnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(iID)), hInstance, nullptr);
		SendMessageW(hControl, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
	};
	Add_Control(L"STATIC", L"서버 IP", 0, 20, 23, 60, 20, -1);
	Add_Control(L"EDIT", L"", WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, 85, 20, 175, 22, ID_EDIT_IP);
	Add_Control(L"STATIC", L"포트", 0, 20, 53, 60, 20, -1);
	Add_Control(L"EDIT", L"", WS_BORDER | WS_TABSTOP | ES_NUMBER, 85, 50, 175, 22, ID_EDIT_PORT);
	Add_Control(L"BUTTON", L"접속", WS_TABSTOP | BS_DEFPUSHBUTTON, 85, 88, 110, 28, IDOK);

	SetDlgItemTextA(hWnd, ID_EDIT_IP, Net::DEFAULT_SERVER_IP);
	SetDlgItemInt(hWnd, ID_EDIT_PORT, Proto::SERVER_PORT, FALSE);

	ShowWindow(hWnd, SW_SHOWNORMAL);
	SetFocus(GetDlgItem(hWnd, ID_EDIT_IP));

	/* 창이 닫힐 때까지. IsDialogMessage가 Tab, Enter, ESC를 처리함 */
	MSG msg{};
	while (IsWindow(hWnd) && GetMessageW(&msg, nullptr, 0, 0) > 0)
	{
		if (!IsDialogMessageW(hWnd, &msg))
		{
			TranslateMessage(&msg);
			DispatchMessageW(&msg);
		}
	}

	return tInput;
}

int APIENTRY wWinMain(_In_ HINSTANCE hInstance, _In_opt_ HINSTANCE, _In_ LPWSTR, _In_ int nCmdShow)
{
#ifdef _DEBUG
	_CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
#endif

	const CONNECT_INPUT tConnect = Show_ConnectWindow(hInstance);
	if (!tConnect.isConfirmed)
		return 0;

	WNDCLASSEXW wcex{};
	wcex.cbSize = sizeof(WNDCLASSEX);
	wcex.style = CS_HREDRAW | CS_VREDRAW;
	wcex.lpfnWndProc = WndProc;
	wcex.hInstance = hInstance;
	wcex.hCursor = LoadCursor(nullptr, IDC_ARROW);
	wcex.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
	wcex.lpszClassName = szWindowClass;
	RegisterClassExW(&wcex);

	g_hInst = hInstance;

	RECT rc = { 0, 0, WINCX, WINCY };
	::AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);

	g_hWnd = CreateWindowW(szWindowClass, szWindowClass, WS_OVERLAPPEDWINDOW,
		CW_USEDEFAULT, 0, rc.right - rc.left, rc.bottom - rc.top, nullptr, nullptr, hInstance, nullptr);
	if (!g_hWnd)
		return FALSE;

	::ShowWindow(g_hWnd, nCmdShow);
	::UpdateWindow(g_hWnd);

	CMainApp* pMainApp = CMainApp::Create();
	if (!pMainApp)
		return FALSE;

	CGameManager* pGameManager = CGameManager::GetInstance();
	Safe_AddRef(pGameManager);

	/* 접속에 실패해도 오프라인으로 계속 실행 */
	if (FAILED(pGameManager->Net_Connect(tConnect.szIP, tConnect.iPort)))
		MessageBoxW(g_hWnd, L"서버에 접속하지 못했습니다. 오프라인으로 실행합니다.", L"서버 접속", MB_OK | MB_ICONWARNING);

	if (FAILED(pGameManager->TimerManager_Add_Timer(TEXT("Timer_Default"))))
		return FALSE;
	if (FAILED(pGameManager->TimerManager_Add_Timer(TEXT("Timer_60"))))
		return FALSE;

	MSG		msg = {};
	float	fTimeAcc = {};

	while (true)
	{
		while (::PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
		{
			if (msg.message == WM_QUIT)
				break;

			TranslateMessage(&msg);
			DispatchMessage(&msg);
		}

		if (msg.message == WM_QUIT)
			break;

		pGameManager->TimerManager_Compute_TimeDelta(TEXT("Timer_Default"));
		fTimeAcc += pGameManager->TimerManager_Get_TimeDelta(TEXT("Timer_Default"));

		if (fTimeAcc >= 1.f / 60.0f)
		{
			pGameManager->TimerManager_Compute_TimeDelta(TEXT("Timer_60"));

			pMainApp->Update(pGameManager->TimerManager_Get_TimeDelta(TEXT("Timer_60")));
			pMainApp->Render();

			fTimeAcc = 0.f;
		}
	}

	Safe_Release(pGameManager);
	Safe_Release(pMainApp);

	return (int)msg.wParam;
}
