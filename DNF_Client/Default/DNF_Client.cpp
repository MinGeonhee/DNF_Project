#include "pch.h"
#include "CMainApp.h"
#include "CGameManager.h"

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

int APIENTRY wWinMain(_In_ HINSTANCE hInstance, _In_opt_ HINSTANCE, _In_ LPWSTR, _In_ int nCmdShow)
{
#ifdef _DEBUG
	_CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
#endif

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
