#include "pch.h"
#include "CToolShell.h"
#include "CGameManager.h"
#include "CToolViewport.h"

USING(Tool)
USING(Engine)

namespace
{
	// 창 크기 프리셋 (클라이언트 영역). 백버퍼는 항상 TOOL_WINCX×TOOL_WINCY(QHD)
	// FHD 모드는 FHD 모니터에서 제목 표시줄·작업 표시줄까지 들어가도록 FHD의 90% (16:9 유지)
	constexpr uint32	WINDOW_FHD_CX = 1920 * 9 / 10;	// 1728
	constexpr uint32	WINDOW_FHD_CY = 1080 * 9 / 10;	// 972
}

CToolShell::CToolShell()
{
}

HRESULT CToolShell::Initialize(HWND hWnd, const CToolContext& tContext)
{
	m_tContext = tContext;

	IMGUI_CHECKVERSION();
	ImGui::CreateContext();

	ImGuiIO& io = ImGui::GetIO();
	io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
	io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
	// ViewportsEnable(창을 메인 창 밖으로 빼기)은 켜지 않는다.
	// 고정 창 + 백버퍼 복사 구조라 메인 창 하나를 전제로 하고, 켜면 모니터별 DPI·추가 스왑체인까지 다뤄야 한다

	// 창 배치 파일. Default(VS 디버깅)와 Bin(exe 직접 실행) 어디서 실행해도 ../Bin이 DNF_Tool/Bin을 가리킨다
	io.IniFilename = "../Bin/imgui_tool.ini";

	ImGui::StyleColorsDark();

	// DPI 배율: 크기·여백은 ScaleAllSizes로, 폰트는 FontScaleDpi로 키운다.
	// 창 크기 배율(1/2 키)도 같은 자리에 곱하므로 원본 스타일을 보관해 두고 Apply_UiScale로 적용한다
	m_tBaseStyle = ImGui::GetStyle();
	m_fDpiScale = ImGui_ImplWin32_GetDpiScaleForHwnd(hWnd);
	Apply_UiScale(1.f);

	// 한글 파일 이름 등을 표시하기 위해 맑은 고딕을 쓴다. 없으면 ImGui 기본 폰트
	// (1.92부터 글리프를 필요할 때 굽기 때문에 한글 범위를 따로 지정하지 않아도 된다)
	if (GetFileAttributesW(L"C:/Windows/Fonts/malgun.ttf") != INVALID_FILE_ATTRIBUTES)
		io.Fonts->AddFontFromFileTTF("C:/Windows/Fonts/malgun.ttf", 16.f);

	if (!ImGui_ImplWin32_Init(hWnd))
		return E_FAIL;
	if (!ImGui_ImplDX11_Init(m_tContext.pDevice.Get(), m_tContext.pContext.Get()))
		return E_FAIL;

	m_bImGuiReady = true;

	// Scene 창은 셸이 하나 만들어 모든 툴에 빌려 준다 (백버퍼가 하나뿐이므로)
	m_pViewport = CToolViewport::Create(m_tContext.pDevice, m_tContext.pContext, m_tContext.pGameManager);
	NULLPTR_RETURN_EFAIL(m_pViewport);
	m_tContext.pViewport = m_pViewport;

	return S_OK;
}

void CToolShell::Update_World(float fTimeDelta)
{
	Apply_RequestedTool();

	if (m_iActiveTool >= 0)
		m_vecTools[m_iActiveTool].pTool->Update_World(fTimeDelta);
}

void CToolShell::Render_World()
{
	if (m_iActiveTool >= 0)
		m_vecTools[m_iActiveTool].pTool->Render_World();
}

void CToolShell::Render_UI()
{
	// 엔진·툴 렌더가 끝난 백버퍼를 ImGui가 덮기 전에 Scene 창용으로 복사한다
	m_pViewport->Capture_Frame();

	// 창 크기 배율은 프레임 밖에서 바꾼다 (프레임 도중에 폰트 크기를 바꾸면 이미 쌓인 글자와 섞인다)
	if (m_fRequestedWindowScale != m_fWindowScale)
		Apply_UiScale(m_fRequestedWindowScale);

	ImGui_ImplDX11_NewFrame();
	ImGui_ImplWin32_NewFrame();
	// Win32 백엔드는 DisplaySize를 창 크기로 넣는다. ImGui는 항상 백버퍼 크기로 그린다
	// (창이 FHD여도 백버퍼는 QHD. 마우스는 WndProc에서 같은 비율로 맞춘다)
	ImGui::GetIO().DisplaySize = ImVec2(static_cast<float>(TOOL_WINCX), static_cast<float>(TOOL_WINCY));
	ImGui::NewFrame();

	Handle_WindowSizeKeys();

	// 순서 중요: 메뉴바가 먼저 화면 위를 차지해야 호스트 창이 남은 영역(WorkPos/WorkSize)을 쓴다
	Draw_MainMenuBar();
	Draw_ToolHost();

	if (m_iActiveTool >= 0)
		m_vecTools[m_iActiveTool].pTool->Draw_Windows();

	ImGui::Render();

	// 엔진 Draw가 끝난 뒤 어떤 타깃이 묶여 있는지에 기대지 않고, 백버퍼를 직접 다시 묶는다
	ComPtr<RTV> pBackBufferRTV = m_tContext.pGameManager->GraphicDevice_Get_RTV();
	ID3D11RenderTargetView* pRTVs[] = { pBackBufferRTV.Get() };
	m_tContext.pContext->OMSetRenderTargets(1, pRTVs, nullptr);

	ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
}

void CToolShell::Handle_WindowSizeKeys()
{
	const ImGuiIO& io = ImGui::GetIO();
	if (io.WantTextInput || io.KeyCtrl || io.KeyAlt || io.KeyShift)
		return;

	if (ImGui::IsKeyPressed(ImGuiKey_1, false))
		Resize_WindowClient(TOOL_WINCX, TOOL_WINCY, "QHD");
	else if (ImGui::IsKeyPressed(ImGuiKey_2, false))
		Resize_WindowClient(WINDOW_FHD_CX, WINDOW_FHD_CY, "FHD");
}

void CToolShell::Resize_WindowClient(uint32 iClientX, uint32 iClientY, const char* pName)
{
	const HWND hWnd = m_tContext.pGameManager->GraphicDevice_Get_HWND();
	const DWORD dwStyle = static_cast<DWORD>(::GetWindowLongPtrW(hWnd, GWL_STYLE));

	// 창이 있는 모니터의 작업 영역(작업 표시줄 제외)
	MONITORINFO tMonitor{ sizeof(MONITORINFO) };
	::GetMonitorInfoW(::MonitorFromWindow(hWnd, MONITOR_DEFAULTTONEAREST), &tMonitor);
	const RECT& rcWork = tMonitor.rcWork;
	const LONG iWorkW = rcWork.right - rcWork.left;
	const LONG iWorkH = rcWork.bottom - rcWork.top;

	RECT rc{ 0, 0, static_cast<LONG>(iClientX), static_cast<LONG>(iClientY) };
	::AdjustWindowRect(&rc, dwStyle, FALSE);
	const LONG iWindowW = rc.right - rc.left;
	const LONG iWindowH = rc.bottom - rc.top;

	// 들어가면 작업 영역 가운데, 안 들어가면(QHD 창을 FHD 모니터에) 제목 표시줄이 보이게 왼쪽 위
	const LONG iX = (iWindowW <= iWorkW) ? rcWork.left + (iWorkW - iWindowW) / 2 : rcWork.left;
	const LONG iY = (iWindowH <= iWorkH) ? rcWork.top + (iWorkH - iWindowH) / 2 : rcWork.top;
	if (!::SetWindowPos(hWnd, nullptr, iX, iY, iWindowW, iWindowH, SWP_NOZORDER | SWP_NOACTIVATE))
		return;

	m_pWindowSizeName = pName;
	m_fRequestedWindowScale = static_cast<float>(TOOL_WINCX) / static_cast<float>(iClientX);
}

void CToolShell::Apply_UiScale(float fWindowScale)
{
	const float fScale = m_fDpiScale * fWindowScale;

	ImGuiStyle tStyle = m_tBaseStyle;
	tStyle.ScaleAllSizes(fScale);
	tStyle.FontScaleDpi = fScale;
	ImGui::GetStyle() = tStyle;

	m_fWindowScale = fWindowScale;
}

void CToolShell::Apply_RequestedTool()
{
	// 탭 전환은 ImGui 프레임 밖(프레임 시작)에서 적용한다.
	// 프레임 도중에 바꾸면 이전 툴 창과 새 툴 창이 한 프레임에 섞여 그려진다
	if (m_iRequestedTool == m_iActiveTool)
		return;
	if (m_iRequestedTool < 0 || m_iRequestedTool >= static_cast<int32>(m_vecTools.size()))
	{
		m_iRequestedTool = m_iActiveTool;
		return;
	}

	TOOL_SLOT& tNext = m_vecTools[m_iRequestedTool];
	if (!tNext.bInitialized)
	{
		if (FAILED(tNext.pTool->Initialize(m_tContext)))
		{
			// 실패하면 이전 툴에 머문다. 다음에 탭을 누르면 다시 시도한다
			m_strStatus = string("툴 초기화 실패: ") + tNext.pTool->Get_Name();
			m_iRequestedTool = m_iActiveTool;
			m_bSyncTabToActive = true;
			return;
		}
		tNext.bInitialized = true;
	}

	if (m_iActiveTool >= 0)
		m_vecTools[m_iActiveTool].pTool->On_Exit();

	m_iActiveTool = m_iRequestedTool;
	tNext.pTool->On_Enter();
	m_strStatus.clear();
}

void CToolShell::Draw_MainMenuBar()
{
	// Ctrl+S = 지금 탭 저장 (메뉴 [저장]과 같다). 글자를 입력하는 중에도 받는다. 이유는 각 탭이 자기 창에 적는다
	const bool bCanSave = m_iActiveTool >= 0 && m_vecTools[m_iActiveTool].pTool->Has_Unsaved();
	const bool bSaveKey = ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S, false);
	if (bCanSave && bSaveKey)
		m_strStatus = FAILED(m_vecTools[m_iActiveTool].pTool->Save()) ? "저장 실패" : "저장했습니다";

	if (!ImGui::BeginMainMenuBar())
		return;

	if (ImGui::BeginMenu("파일"))
	{
		if (ImGui::MenuItem("저장", "Ctrl+S", false, bCanSave))
			m_strStatus = FAILED(m_vecTools[m_iActiveTool].pTool->Save()) ? "저장 실패" : "저장했습니다";

		ImGui::Separator();

		// WndProc의 종료 흐름(WM_CLOSE → WM_DESTROY)을 그대로 탄다
		if (ImGui::MenuItem("종료"))
			::PostMessage(m_tContext.pGameManager->GraphicDevice_Get_HWND(), WM_CLOSE, 0, 0);

		ImGui::EndMenu();
	}

	if (m_iActiveTool >= 0)
		m_vecTools[m_iActiveTool].pTool->Draw_Menu();

	Draw_MenuBarStatus();

	ImGui::EndMainMenuBar();
}

void CToolShell::Draw_MenuBarStatus()
{
	// 메뉴바 오른쪽 끝에 [상태 메시지 | 현재 툴 | FPS]를 구분선으로 나눠 붙인다
	char szFps[32]{};
	snprintf(szFps, sizeof(szFps), "%.0f FPS", ImGui::GetIO().Framerate);

	vector<const char*> vecItems;
	if (!m_strStatus.empty())
		vecItems.push_back(m_strStatus.c_str());
	if (m_iActiveTool >= 0)
		vecItems.push_back(m_vecTools[m_iActiveTool].pTool->Get_Name());

	// 창 크기 (1 = QHD, 2 = FHD)
	char szWindowSize[32]{};
	snprintf(szWindowSize, sizeof(szWindowSize), "창 %s (1/2)", m_pWindowSizeName);
	vecItems.push_back(szWindowSize);
	vecItems.push_back(szFps);

	// 오른쪽 정렬을 위해 전체 폭을 먼저 잰다. 메뉴바의 구분선은 좌우로 ItemSpacing만큼 자리를 차지한다
	const ImGuiStyle& tStyle = ImGui::GetStyle();
	const float fSeparatorWidth = tStyle.ItemSpacing.x * 2.f + 1.f;
	float fTotalWidth = fSeparatorWidth * static_cast<float>(vecItems.size() - 1);
	for (const char* pItem : vecItems)
		fTotalWidth += ImGui::CalcTextSize(pItem).x;

	// FPS 숫자 폭이 바뀌어도 앞의 메뉴와 겹치지 않도록, 남은 자리가 모자라면 그냥 이어서 그린다
	const float fStartX = ImGui::GetWindowWidth() - fTotalWidth - tStyle.WindowPadding.x;
	if (fStartX > ImGui::GetCursorPosX())
		ImGui::SetCursorPosX(fStartX);

	for (size_t i = 0; i < vecItems.size(); ++i)
	{
		if (i > 0)
			ImGui::Separator();

		// 상태 메시지(오류 등)만 눈에 띄게 색을 바꾼다
		const bool bIsStatus = !m_strStatus.empty() && 0 == i;
		if (bIsStatus)
			ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.f, 0.45f, 0.4f, 1.f));
		ImGui::TextUnformatted(vecItems[i]);
		if (bIsStatus)
			ImGui::PopStyleColor();
	}
}

void CToolShell::Draw_ToolHost()
{
	// 메뉴바·상태바를 뺀 영역을 덮는 고정 창. 탭 막대와 툴별 도킹스페이스를 담는다
	const ImGuiViewport* pViewport = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(pViewport->WorkPos);
	ImGui::SetNextWindowSize(pViewport->WorkSize);

	const ImGuiWindowFlags eFlags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove
		| ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus
		| ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings;

	ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
	ImGui::Begin("##ToolHost", nullptr, eFlags);
	ImGui::PopStyleVar(2);

	// 탭: 클릭은 요청만 남기고, 실제 전환은 다음 프레임 시작(Apply_RequestedTool)에서 한다
	if (ImGui::BeginTabBar("##ToolTabs"))
	{
		// 전환이 실패해 이전 툴에 머문 경우, ImGui 탭 선택을 실제 활성 툴로 되돌린다.
		// 되돌리는 프레임에는 요청을 받지 않는다 (실패한 탭이 아직 선택돼 있어 재요청이 반복되므로)
		const bool bSyncTab = m_bSyncTabToActive;
		m_bSyncTabToActive = false;

		for (int32 i = 0; i < static_cast<int32>(m_vecTools.size()); ++i)
		{
			const ImGuiTabItemFlags eTabFlags = (bSyncTab && i == m_iActiveTool)
				? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None;

			if (ImGui::BeginTabItem(m_vecTools[i].pTool->Get_Name(), nullptr, eTabFlags))
			{
				if (!bSyncTab && i != m_iActiveTool)
					m_iRequestedTool = i;
				ImGui::EndTabItem();
			}
		}
		ImGui::EndTabBar();
	}

	// 툴마다 도킹스페이스 ID를 따로 둬 탭을 바꿔도 각 툴의 창 배치가 유지되게 한다.
	// 비활성 툴은 KeepAliveOnly로 제출한다. 제출하지 않으면 그 툴 창들의 도킹이 풀린다.
	// 단, 한 번도 들어가지 않은 툴은 제출하지 않는다. KeepAliveOnly도 노드를 만들어 버려서
	// 처음 들어갈 때 "노드가 없으면 기본 배치" 조건이 깨지기 때문이다
	for (int32 i = 0; i < static_cast<int32>(m_vecTools.size()); ++i)
	{
		CToolBase* pTool = m_vecTools[i].pTool;
		const string strDockName = string("Dock_") + pTool->Get_Name();
		const ImGuiID iDockID = ImGui::GetID(strDockName.c_str());

		if (i != m_iActiveTool)
		{
			if (m_vecTools[i].bInitialized)
				ImGui::DockSpace(iDockID, ImVec2(0.f, 0.f), ImGuiDockNodeFlags_KeepAliveOnly);
			continue;
		}

		// ini에 배치가 없으면(처음 실행) 툴이 기본 배치를 만든다
		if (nullptr == ImGui::DockBuilderGetNode(iDockID))
		{
			ImGui::DockBuilderAddNode(iDockID, ImGuiDockNodeFlags_DockSpace);
			ImGui::DockBuilderSetNodeSize(iDockID, ImGui::GetContentRegionAvail());
			pTool->Build_DefaultLayout(iDockID);
			ImGui::DockBuilderFinish(iDockID);
		}

		ImGui::DockSpace(iDockID, ImVec2(0.f, 0.f));
	}

	ImGui::End();
}

CToolShell* CToolShell::Create(HWND hWnd, const CToolContext& tContext)
{
	CToolShell* pInstance = new CToolShell;

	if (FAILED(pInstance->Initialize(hWnd, tContext)))
	{
		MSG_BOX("Failed to Create : CToolShell");
		Safe_Release(pInstance);
		return nullptr;
	}

	return pInstance;
}

void CToolShell::Free()
{
	__super::Free();

	// 툴이 ImGui 텍스처 등을 들고 있을 수 있으므로 ImGui보다 먼저 해제한다
	for (TOOL_SLOT& tSlot : m_vecTools)
		Safe_Release(tSlot.pTool);
	m_vecTools.clear();

	// 툴이 빌려 쓰던 뷰포트는 툴을 모두 해제한 뒤에 해제한다
	m_tContext.pViewport = nullptr;
	Safe_Release(m_pViewport);

	if (m_bImGuiReady)
	{
		ImGui_ImplDX11_Shutdown();
		ImGui_ImplWin32_Shutdown();
	}
	if (nullptr != ImGui::GetCurrentContext())
		ImGui::DestroyContext();
}
