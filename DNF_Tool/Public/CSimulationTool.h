#pragma once

#include "CToolBase.h"
#include "CSimulationState.h"
#include "CBossSimState.h"
#include "BossSimPanel.h"	// HAZARD_DRAW_UI
#include "CBossDataState.h"

NS_BEGIN(Tool)
FD CToolViewport;
FD CAnimSpriteSet;

// 월드(바닥 평면, 월드 픽셀) ↔ 게임 픽셀(백버퍼) 변환. 변환은 이 타입에만 둔다.
// 게임 픽셀 ↔ ImGui 화면 좌표는 CToolViewport가 맡는다 (Game_To_Screen / Get_MouseInGame).
// 지금은 고정 오프셋 + 배율 하나 (팬·줌 없음). 게임 픽셀 = vOffset + 월드 * fScale
struct SIMULATION_VIEW
{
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
};

// 이번 프레임의 마우스 위치 (Scene 창을 그린 뒤 한 번 구해 입력·오버레이·패널이 같이 읽는다)
struct SIMULATION_MOUSE
{
	bool			bInScene{ false };		// 이미지 위인가 (레터박스·Scene 밖이면 false)
	XMFLOAT2		vGame{ 0.f, 0.f };
	Shared::VEC2	vWorld;
};

// Simulation 탭: SharedLib(맵 충돌 등)의 함수를 호출하고 결과를 Scene 창 위에 그린다 ("클라 역할").
// 계산·SharedLib 호출은 CSimulationState만 한다. 이 클래스는 입력을 상태에 넘기고, 상태를 읽어 그리기만 한다.
class CSimulationTool final : public CToolBase
{
private:
	explicit CSimulationTool() = default;
	virtual ~CSimulationTool() = default;

public:
	virtual const char*		Get_Name() const override { return "Simulation"; }
	virtual HRESULT			Initialize(const CToolContext& tContext) override;
	// 시뮬 진행 (서버 역할): Dummy 틱
	virtual void			Update_World(float fTimeDelta) override;
	virtual void			Draw_Windows() override;
	virtual void			Build_DefaultLayout(ImGuiID iDockspaceID) override;
	// 저장하는 것은 보스 데이터 창의 파일 묶음뿐 (나머지 창은 검사용 편집본)
	virtual bool			Has_Unsaved() const override { return m_tBossData.Is_Loaded() && m_tBossData.Is_Dirty(); }
	virtual HRESULT			Save() override { return m_tBossData.Save() ? S_OK : E_FAIL; }

private:
	// 격자 전체가 화면에 들어오게 보기를 맞춘다. 격자가 없으면 배율 1, 원점 (0, 0)
	void					Fit_ViewToGrid();
	// Scene 위 마우스: 왼쪽 클릭·드래그 = 시작점(박스 위치, DUMMY 모드는 Dummy 위치), 오른쪽 = 끝점
	void					Handle_SceneInput(const SIMULATION_MOUSE& tMouse);
	// DUMMY 모드 키 입력 (WASD·방향키) → 이동 방향. Scene 창에 포커스가 있을 때만
	void					Handle_DummyKeys();

	// Scene 이미지 위에 디버그 도형을 그린다 (창을 같은 이름으로 다시 열어 이어 그린다)
	void					Draw_SceneOverlay(const SIMULATION_MOUSE& tMouse);
	void					Draw_Grid(ImDrawList* pDrawList, const SIMULATION_MOUSE& tMouse) const;
	void					Draw_RayBox(ImDrawList* pDrawList) const;
	void					Draw_SweepQuery(ImDrawList* pDrawList) const;	// 박스 스윕·격자 스윕 공용
	void					Draw_MoveSlide(ImDrawList* pDrawList) const;
	void					Draw_Dummy(ImDrawList* pDrawList) const;
	// 방 이벤트 창의 보스·참가 플레이어 (모드와 상관없이 위에 겹쳐 그린다). 보스 검사 상태를 읽기만 한다
	void					Draw_BossRoom(ImDrawList* pDrawList) const;

	// ---- tool-hazard: 장판 그리기 (계산은 SharedLib, 여기는 그리기 변환만) ----
	// 창에서 다시 읽기를 누른 그림의 sprite.json을 읽는다. 처음 읽을 때 텍스처 크기·중심 기본값을 넣는다
	void					Reload_HazardVisuals();
	// 장판 창의 미리보기 하나: 바탕·채움 텍스처 + 판정 외곽선
	void					Draw_HazardPreview(ImDrawList* pDrawList) const;
	void					Draw_HazardShape(ImDrawList* pDrawList, const Shared::HAZARD_GEOMETRY& tGeometry,
								const Shared::COMPILED_HAZARD& tHazard, uint32 iElapsed, float fAlpha) const;
	// 텍스처 프레임 하나를 판정 모양에 맞춰 바닥처럼 눌러 그린다 (프레임 → 크기 → 축 회전 → 세로 k배 → 중심)
	void					Draw_HazardSprite(ImDrawList* pDrawList, const CAnimSpriteSet* pSet, const HAZARD_VISUAL_UI& tVisual,
								int32 iFrame, const Shared::HAZARD_GEOMETRY& tGeometry, float fAlpha) const;
	// 6단계 줍기 물체: 바닥 수명 원(가운데부터 차오름) + 떠 있는 구슬. 생성 직후 0.3초는 슬롯 위치에서 튀어나오는 포물선
	void					Draw_ToolPickups(ImDrawList* pDrawList) const;
	void					Draw_Tether(ImDrawList* pDrawList) const;		// 줄기 끊기 (보스 줄기·X·플레이어 줄기)
	// 5단계 추적 장판: 안쪽 원(추적 진행 = 경과 / 추적 틱)과 연출 투사체(마름모, SharedLib Get_ProjectilePose)
	void					Draw_HazardTrack(ImDrawList* pDrawList, const TOOL_HAZARD& tHazard, uint32 iElapsed, float fAlpha) const;
	// 진행 채움: 진행도 fProgress(0~1)만큼 모양 안을 반투명으로 채운다. 점 변환은 외곽선과 같다
	void					Draw_HazardProgress(ImDrawList* pDrawList, const Shared::HAZARD_GEOMETRY& tGeometry, float fProgress, ImU32 iColor) const;
	// 판정 외곽선: 정규화 공간에서 테두리 점을 찍어 SharedLib From_FloorSpace로 월드로 되돌린다
	void					Draw_HazardOutline(ImDrawList* pDrawList, const Shared::HAZARD_GEOMETRY& tGeometry, ImU32 iColor) const;

	void					Draw_PanelWindow(const SIMULATION_MOUSE& tMouse);
	void					Draw_QueryPanel();
	void					Draw_ResultPanel() const;
	void					Draw_DummyPanel();

	// 월드 → 화면. 이번 프레임에 Scene 이미지가 있을 때만 부른다 (없으면 (0, 0))
	ImVec2					World_To_Screen(const Shared::VEC2& vWorld) const;

private:
	CToolViewport*			m_pViewport{ nullptr };			// 셸 소유, 빌려 씀
	CSimulationState		m_tState;
	CBossSimState			m_tBossState;					// 보스 로직 검사 (충돌 검사와 책임이 달라 따로)
	CBossDataState			m_tBossData;					// 보스 데이터 파일 묶음 편집 (보스 데이터 창. 적용하면 m_tBossState 로)
	SIMULATION_VIEW			m_tView;
	int32					m_iDragButton{ -1 };			// Scene에서 누르기 시작한 마우스 버튼 (없으면 -1)

	// tool-hazard: 장판 그림. [종류][0 = 바탕, 1 = 채움]. 설정은 m_tHazardUI, 시트는 여기 (소유)
	ComPtr<Device>			m_pDevice;
	ComPtr<DeviceContext>	m_pContext;
	HAZARD_DRAW_UI			m_tHazardUI;
	ComPtr<ID3D11BlendState>	m_pAdditiveBlend;		// 가산 그림용 (ImGui 그리기 콜백에서 잠깐 바꾼다)
	std::array<std::array<CAnimSpriteSet*, 2>, HAZARD_KIND_COUNT>	m_arrHazardSets{};

public:
	static CSimulationTool*	Create() { return new CSimulationTool(); }
	virtual void			Free() override;
};

NS_END
