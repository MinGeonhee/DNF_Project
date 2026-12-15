#pragma once

#include "CToolBase.h"

NS_BEGIN(Tool)

// 툴이 몇 개든 바뀌지 않는 공용 화면: ImGui 초기화, 메뉴바(오른쪽에 상태 표시), 툴 탭, 툴별 도킹스페이스.
// 툴을 추가할 때 이 클래스는 고치지 않는다. Register_Tool 한 줄만 추가한다.
class CToolShell final : public CBase
{
private:
	struct TOOL_SLOT
	{
		CToolBase*		pTool{ nullptr };
		bool			bInitialized{ false };
	};

private:
	explicit CToolShell();
	virtual ~CToolShell() = default;

public:
	HRESULT					Initialize(HWND hWnd, const CToolContext& tContext);

	// 툴 등록. 탭 순서 = 등록 순서. 초기화는 처음 탭에 들어갈 때 한다
	template<typename T, typename... Args>
	HRESULT					Register_Tool(Args&&... args)
	{
		T* pTool = T::Create(std::forward<Args>(args)...);
		NULLPTR_RETURN_EFAIL(pTool);
		m_vecTools.push_back(TOOL_SLOT{ pTool, false });
		return S_OK;
	}

	// 엔진 Update 뒤에 호출: 대기 중인 탭 전환을 적용하고 활성 툴의 오브젝트를 갱신한다
	void					Update_World(float fTimeDelta);
	// 엔진 Draw 뒤에 호출: 활성 툴의 오브젝트를 렌더한다
	void					Render_World();
	// EndFrame(Present) 직전에 호출: ImGui 한 프레임을 만들고 백버퍼에 그린다
	void					Render_UI();

private:
	void					Apply_RequestedTool();
	void					Draw_MainMenuBar();
	void					Draw_MenuBarStatus();	// 메뉴바 오른쪽: 상태 메시지 | 현재 툴 | FPS
	void					Draw_ToolHost();
	// 1 = 창 QHD, 2 = 창 FHD. 글자 입력 중이면 받지 않는다
	void					Handle_WindowSizeKeys();
	// 창 클라이언트 크기만 바꾼다. 백버퍼(TOOL_WINCX×TOOL_WINCY)는 그대로이고 DXGI가 창 크기로 늘이고 줄인다
	void					Resize_WindowClient(uint32 iClientX, uint32 iClientY, const char* pName);
	// 원본 스타일에 (DPI × 창 배율)을 곱해 다시 적용한다. ImGui 프레임 밖(NewFrame 전)에서만 부른다
	void					Apply_UiScale(float fWindowScale);

private:
	CToolContext			m_tContext{};
	CToolViewport*			m_pViewport{ nullptr };	// 소유. m_tContext.pViewport는 같은 포인터를 빌려 준 것
	vector<TOOL_SLOT>		m_vecTools;

	int32					m_iActiveTool{ -1 };	// 현재 툴
	int32					m_iRequestedTool{ 0 };	// 탭 클릭으로 요청된 툴 (다음 프레임 시작에 적용)

	bool					m_bSyncTabToActive{ false };	// 전환 실패 시 탭 선택을 활성 툴로 되돌릴지
	string					m_strStatus;			// 메뉴바 오른쪽 상태 메시지 (초기화 실패 등)
	bool					m_bImGuiReady{ false };
	const char*				m_pWindowSizeName{ "QHD" };	// 메뉴바 표시용 (지금 창 크기)

	// 창 크기 배율: 백버퍼 ÷ 창. FHD 창이면 화면이 0.75배로 줄어 보이므로 UI를 1.333배로 그려 글씨 크기를 되돌린다
	ImGuiStyle				m_tBaseStyle{};				// 배율을 곱하기 전 원본 (ScaleAllSizes는 되돌릴 수 없어 원본에서 매번 다시 곱한다)
	float					m_fDpiScale{ 1.f };
	float					m_fWindowScale{ 1.f };		// 지금 적용된 배율
	float					m_fRequestedWindowScale{ 1.f };	// 키 입력으로 요청된 배율 (다음 프레임 시작에 적용)

public:
	virtual void			Free() override;
	static CToolShell*		Create(HWND hWnd, const CToolContext& tContext);
};

NS_END
