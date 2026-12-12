#include "pch.h"
#include "CToolApp.h"
#include "CGameManager.h"
#include <windowsx.h>

USING(Tool)
USING(Engine)

HWND		g_hWnd;
HINSTANCE	g_hInst;

static const WCHAR* szWindowClass = L"DNF_Tool";

// imgui_impl_win32.h에서 '#if 0'으로 막혀 있어 직접 선언한다 (구현은 엔진 DLL이 export)
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

// 창(클라이언트) 좌표 → 백버퍼 좌표. 창 크기를 FHD로 줄이면(CToolShell 1/2 키) 백버퍼(QHD)는 그대로이고
// DXGI가 화면을 창 크기로 줄여 보여 준다. ImGui는 백버퍼 크기로 그리므로 마우스 입력도 같은 비율로 키운다
static LPARAM Scale_MouseToBackBuffer(HWND hWnd, LPARAM lParam)
{
	RECT rc{};
	if (!::GetClientRect(hWnd, &rc) || rc.right <= 0 || rc.bottom <= 0)
		return lParam;

	const int iX = ::MulDiv(GET_X_LPARAM(lParam), static_cast<int>(TOOL_WINCX), rc.right);
	const int iY = ::MulDiv(GET_Y_LPARAM(lParam), static_cast<int>(TOOL_WINCY), rc.bottom);
	return MAKELPARAM(static_cast<WORD>(iX), static_cast<WORD>(iY));
}

static bool Is_ClientMouseMessage(UINT message)
{
	switch (message)
	{
	case WM_MOUSEMOVE:
	case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_LBUTTONDBLCLK:
	case WM_RBUTTONDOWN: case WM_RBUTTONUP: case WM_RBUTTONDBLCLK:
	case WM_MBUTTONDOWN: case WM_MBUTTONUP: case WM_MBUTTONDBLCLK:
	case WM_XBUTTONDOWN: case WM_XBUTTONUP: case WM_XBUTTONDBLCLK:
		return true;
	}
	return false;
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
	// ImGui 컨텍스트는 툴 셸이 만든다. 만들어지기 전(엔진 초기화 중)에는 넘기지 않는다
	if (nullptr != ImGui::GetCurrentContext())
	{
		const LPARAM lImGuiParam = Is_ClientMouseMessage(message) ? Scale_MouseToBackBuffer(hWnd, lParam) : lParam;
		if (ImGui_ImplWin32_WndProcHandler(hWnd, message, wParam, lImGuiParam))
			return true;
	}

	switch (message)
	{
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

	// 창을 만들기 전에 DPI 인식을 켠다. 끄면 Windows가 창을 비트맵으로 늘려 글자가 흐려지고,
	// 클라이언트 크기(=백버퍼)가 배율만큼 달라진다
	ImGui_ImplWin32_EnableDpiAwareness();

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

	// 창 크기 고정: 크기 조절 테두리와 최대화 버튼을 뺀다 (엔진 Resize 미지원, TOOL.md 5절).
	// 실행 중에는 1/2 키로 창 크기만 QHD/FHD로 바꾼다 (백버퍼는 그대로, CToolShell::Handle_WindowSizeKeys)
	const DWORD dwStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;

	RECT rc = { 0, 0, (LONG)TOOL_WINCX, (LONG)TOOL_WINCY };
	::AdjustWindowRect(&rc, dwStyle, FALSE);

	g_hWnd = CreateWindowW(szWindowClass, szWindowClass, dwStyle,
		CW_USEDEFAULT, 0, rc.right - rc.left, rc.bottom - rc.top, nullptr, nullptr, hInstance, nullptr);
	if (!g_hWnd)
		return FALSE;

	::ShowWindow(g_hWnd, nCmdShow);
	::UpdateWindow(g_hWnd);

	CToolApp* pToolApp = CToolApp::Create();
	if (!pToolApp)
		return FALSE;

	CGameManager* pGameManager = CGameManager::GetInstance();
	Safe_AddRef(pGameManager);

	if (FAILED(pGameManager->TimerManager_Add_Timer(TEXT("Timer_Default"))) ||
		FAILED(pGameManager->TimerManager_Add_Timer(TEXT("Timer_60"))))
	{
		Safe_Release(pGameManager);
		Safe_Release(pToolApp);
		return FALSE;
	}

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

			pToolApp->Update(pGameManager->TimerManager_Get_TimeDelta(TEXT("Timer_60")));
			pToolApp->Render();

			fTimeAcc = 0.f;
		}
	}

	Safe_Release(pGameManager);
	Safe_Release(pToolApp);

	return (int)msg.wParam;
}
