#pragma once

#include "CToolBase.h"
#include "CMapState.h"

NS_BEGIN(Tool)
FD CToolViewport;

// 월드(바닥 평면, 월드 픽셀) ↔ 게임 픽셀(백버퍼) 변환. 변환은 이 타입에만 둔다.
// 게임 픽셀 ↔ ImGui 화면 좌표는 CToolViewport가 맡는다 (Game_To_Screen / Get_MouseInGame).
// 게임 픽셀 = vOffset + 월드 * fScale. Simulation 탭(SIMULATION_VIEW)과 달리 팬·줌으로 바뀐다
struct MAP_VIEW
{
	static constexpr float	MIN_SCALE = 0.05f;
	static constexpr float	MAX_SCALE = 20.f;

	XMFLOAT2		vOffset{ 0.f, 0.f };	// 월드 (0, 0)이 놓이는 게임 픽셀
	float			fScale{ 1.f };			// 월드 1픽셀 = 게임 몇 픽셀

	XMFLOAT2		World_To_Game(const Shared::VEC2& vWorld) const
	{
		return XMFLOAT2(vOffset.x + vWorld.fX * fScale, vOffset.y + vWorld.fY * fScale);
	}
	Shared::VEC2	Game_To_World(const XMFLOAT2& vGame) const
	{
		return Shared::VEC2{ (vGame.x - vOffset.x) / fScale, (vGame.y - vOffset.y) / fScale };
	}

	// 팬: 화면을 게임 픽셀 단위로 민다
	void			Pan(const XMFLOAT2& vGameDelta)
	{
		vOffset.x += vGameDelta.x;
		vOffset.y += vGameDelta.y;
	}
	// 줌: vGamePivot 아래의 월드 지점이 그 자리에 남도록 배율을 바꾼다
	void			Zoom_At(const XMFLOAT2& vGamePivot, float fFactor)
	{
		const Shared::VEC2 vWorldPivot = Game_To_World(vGamePivot);
		fScale = std::clamp(fScale * fFactor, MIN_SCALE, MAX_SCALE);
		vOffset.x = vGamePivot.x - vWorldPivot.fX * fScale;
		vOffset.y = vGamePivot.y - vWorldPivot.fY * fScale;
	}
};

// 이번 프레임의 마우스 위치 (Scene 창을 그린 뒤 한 번 구해 입력·오버레이·패널이 같이 읽는다)
struct MAP_MOUSE
{
	bool			bInScene{ false };		// 이미지 위인가 (레터박스·Scene 밖이면 false)
	XMFLOAT2		vGame{ 0.f, 0.f };
	Shared::VEC2	vWorld;
};

// Scene 편집 도구. 칠하기(3단계): 왼쪽 버튼 = 막힘, 오른쪽 버튼 = 이동 가능. 스폰·origin(4단계): 왼쪽 버튼만
enum class MAP_EDIT_TOOL : uint8
{
	BRUSH,		// 누름~뗌 동안 지나간 칸 (붓 크기 1~3)
	RECT,		// 누른 칸 ~ 뗀 칸 사각 영역
	FILL,		// 누른 칸과 같은 값인 4방향 연결 영역
	SPAWN,		// 빈 곳 클릭 = 추가, 스폰 클릭 = 선택, 드래그 = 이동
	ORIGIN,		// 드래그 = 격자 전체 이동 (origin)
};

// 저장 안 한 변경을 버릴 수 있는 파일 동작 (확인 창을 거친 뒤 실행한다, 5단계)
enum class MAP_FILE_ACTION : uint8
{
	NONE,
	NEW,		// 새 맵 패널 입력값으로 만들기
	OPEN,		// 맵 파일 고르기 → 열기
};

// Scene에서 누른 뒤 떼기 전까지의 입력 상태 (그리기 쪽 입력 상태. 문서는 CMapState가 고친다)
struct MAP_EDIT_INPUT
{
	bool				bActive{ false };		// Scene에서 누르기 시작해 아직 떼지 않았다
	ImGuiMouseButton	iButton{ ImGuiMouseButton_Left };
	bool				bWalkable{ false };		// 칠하기: 이번 입력이 칠하는 값 (iButton으로 정해진다)
	Shared::CELL_COORD	tStartCell;				// 칠하기: 누른 칸 (사각)
	Shared::CELL_COORD	tLastCell;				// 칠하기: 지난 프레임의 마우스 칸 (붓 선 잇기, 사각 끝 칸)
	int32				iSpawn{ -1 };			// 스폰: 끌고 있는 스폰 순번 (-1이면 없음)
	Shared::VEC2		vStartMouse;			// 스폰·origin: 누른 곳 (월드)
	Shared::VEC2		vStartValue;			// 스폰·origin: 누를 때의 스폰 위치·origin
};

// Map 탭: 이동 가능 영역(타일 격자)과 스폰 지점을 편집해 SharedLib 맵 파일로 저장한다 (Docs/Work/tool-map.md).
// 문서 수정·SharedLib 호출은 CMapState만 한다. 이 클래스는 입력을 상태에 넘기고, 상태를 읽어 그리기만 한다.
// 보기(팬·줌)와 패널 입력값은 그리기 쪽 상태라 이 클래스가 들고 있는다
class CMapTool final : public CToolBase
{
private:
	explicit CMapTool() = default;
	virtual ~CMapTool() = default;

public:
	virtual const char*		Get_Name() const override { return "Map"; }
	virtual HRESULT			Initialize(const CToolContext& tContext) override;
	virtual void			Draw_Windows() override;
	virtual void			Build_DefaultLayout(ImGuiID iDockspaceID) override;

private:
	// 격자 전체가 화면에 들어오게 보기를 맞춘다. 맵이 없으면 배율 1, 원점 (0, 0)
	void					Fit_ViewToGrid();
	// Scene 위 보기 조작: 가운데 버튼 드래그 = 팬, 휠 = 마우스 위치 기준 줌
	void					Handle_ViewInput(const MAP_MOUSE& tMouse);
	// Scene 위 편집 입력 (도구별). 팬 중에는 시작하지 않는다
	void					Handle_EditInput(const MAP_MOUSE& tMouse);
	// 누를 때 도구별 처리. 칠하기·스폰 추가 등 바로 일어나는 수정도 여기서
	void					Begin_EditInput(const MAP_MOUSE& tMouse, ImGuiMouseButton iButton);
	// Ctrl+Z / Ctrl+Y (Ctrl+Shift+Z), Delete(선택한 스폰 삭제).
	// Map 탭 창(Scene·패널)에 포커스가 있고 글자 입력 중이 아닐 때만
	void					Handle_Shortcuts();
	// 되돌리기 등으로 스폰 수가 줄었으면 선택을 푼다
	void					Validate_Selection();
	// 화면에서 마우스에 가장 가까운 스폰 (SPAWN_PICK_RADIUS 안). 없으면 -1
	int32					Pick_Spawn(const MAP_MOUSE& tMouse) const;

	// Scene 이미지 위에 격자를 그린다 (창을 같은 이름으로 다시 열어 이어 그린다)
	void					Draw_SceneOverlay(const MAP_MOUSE& tMouse) const;
	void					Draw_Grid(ImDrawList* pDrawList, const MAP_MOUSE& tMouse) const;
	// 칠할 칸 미리보기: 붓 크기만큼의 테두리, 사각 드래그 중이면 사각 영역 (칠하기 도구일 때만)
	void					Draw_PaintPreview(ImDrawList* pDrawList, const MAP_MOUSE& tMouse) const;
	// 스폰 점과 ID. 막힌 칸·격자 밖이거나 ID가 비면 빨강 (저장 때 Parse_Map이 막을 것의 미리보기)
	void					Draw_Spawns(ImDrawList* pDrawList) const;
	// 스폰이 저장 검증을 통과할지 (위치가 이동 가능 칸, ID가 비지 않음). 미리보기 격자가 없으면 false
	bool					Is_SpawnValid(const Shared::SPAWN_POINT& tSpawn) const;
	// 두 칸을 모서리로 하는 영역의 월드 상자 (양 끝 칸 포함)
	Shared::AABB2			Get_CellRangeBox(const Shared::CELL_COORD& tCornerA, const Shared::CELL_COORD& tCornerB) const;

	void					Draw_Background(ImDrawList* pDrawList) const;

	// 배경 PNG 고르기 → 텍스처 생성 → 상태에 정보 넘기기. 실패하면 이전 배경을 그대로 두고 오류만 남긴다
	void					Open_Background();
	// 상태의 배경 정보(맵 열기로 바뀜)로 텍스처를 다시 만든다. 이미지를 못 읽으면 정보는 두고 그림만 없다
	void					Reload_BackgroundTexture();

	// 파일 (5단계). 새 맵·열기는 저장 안 한 변경이 있으면 확인 창을 먼저 띄운다
	void					Request_FileAction(MAP_FILE_ACTION eAction);
	void					Execute_FileAction(MAP_FILE_ACTION eAction);
	// 경로가 없거나 bSaveAs면 저장 창. 성공하면 true
	bool					Save_Map(bool bSaveAs);
	void					Set_FileMessage(const std::string& strMessage, bool bError);

	void					Draw_PanelWindow(const MAP_MOUSE& tMouse);
	void					Draw_FilePanel();
	void					Draw_NewMapPanel();
	void					Draw_GridInfoPanel(const MAP_MOUSE& tMouse) const;
	void					Draw_ToolPanel();
	void					Draw_GridEditPanel();
	void					Draw_SpawnPanel();
	void					Draw_BackgroundPanel();
	void					Draw_ViewPanel();

	// 월드 → 화면. 이번 프레임에 Scene 이미지가 있을 때만 부른다 (없으면 (0, 0))
	ImVec2					World_To_Screen(const Shared::VEC2& vWorld) const;

private:
	CToolViewport*			m_pViewport{ nullptr };			// 셸 소유, 빌려 씀
	CMapState				m_tState;
	MAP_VIEW				m_tView;
	MAP_NEW_DESC			m_tNewMapDesc;					// 새 맵 패널 입력값
	bool					m_bPanning{ false };			// Scene에서 가운데 버튼으로 팬을 시작했는가
	XMFLOAT2				m_vPanLastGame{ 0.f, 0.f };		// 팬 중 지난 프레임의 마우스 (게임 픽셀)
	float					m_fCellOpacity{ 0.55f };		// 칸 채우기 불투명도 (배경이 비쳐 보이게. 보기 설정)

	MAP_EDIT_TOOL			m_eTool{ MAP_EDIT_TOOL::BRUSH };
	int32					m_iBrushSize{ 1 };				// 1 ~ 3칸
	MAP_EDIT_INPUT			m_tInput;
	int32					m_iSelectedSpawn{ -1 };			// 선택한 스폰 순번 (UI 상태. 문서가 바뀌면 Validate_Selection)
	bool					m_bPanelFocused{ false };		// 지난 프레임에 패널 창에 포커스가 있었는가 (단축키)

	MAP_FILE_ACTION			m_ePendingAction{ MAP_FILE_ACTION::NONE };	// 확인 창을 기다리는 동작
	std::string				m_strFileMessage;				// 마지막 저장·열기 결과 (UTF-8)
	bool					m_bFileMessageError{ false };

	ComPtr<Device>						m_pDevice;					// 배경 텍스처 생성
	ComPtr<ID3D11ShaderResourceView>	m_pBackgroundSRV;			// 배경 이미지 (정보는 m_tState.Get_Background())
	std::string							m_strBackgroundError;		// 마지막 배경 열기 실패 이유 (UTF-8)
	bool								m_bComInitialized{ false };	// PNG(WIC)·고르기 창에 필요. 이 툴이 올린 몫만 내린다 (TOOL.md 6절)

public:
	virtual void			Free() override;
	static CMapTool*		Create() { return new CMapTool(); }
};

NS_END
