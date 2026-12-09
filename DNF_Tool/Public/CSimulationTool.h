#pragma once

#include "CToolBase.h"
#include "SharedMath.h"		// SharedLib 바닥 평면 타입 (Shared::VEC2)

NS_BEGIN(Tool)
FD CToolViewport;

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

// Simulation 탭: SharedLib(맵 충돌 등)의 함수를 호출하고 결과를 Scene 창 위에 그린다.
// 계산은 SharedLib만 한다. 이 툴은 호출하고 그리기만 한다 (Docs/Work/tool-simulation.md).
// 지금: 골격 + 월드 좌표 변환·마우스 좌표 표시. 격자 표시는 CTileGrid 구현 후 (2단계)
class CSimulationTool final : public CToolBase
{
private:
	explicit CSimulationTool() = default;
	virtual ~CSimulationTool() = default;

public:
	virtual const char*		Get_Name() const override { return "Simulation"; }
	virtual HRESULT			Initialize(const CToolContext& tContext) override;
	virtual void			Draw_Windows() override;
	virtual void			Build_DefaultLayout(ImGuiID iDockspaceID) override;

private:
	// Scene 이미지 위에 디버그 도형을 그린다 (창을 같은 이름으로 다시 열어 이어 그린다)
	void					Draw_SceneOverlay();
	void					Draw_PanelWindow();

private:
	CToolViewport*			m_pViewport{ nullptr };			// 셸 소유, 빌려 씀
	SIMULATION_VIEW			m_tView;
	bool					m_bLinkCheckHit{ false };		// 링크 확인용 Raycast_Box 호출 결과 (빈 구현이면 false)

public:
	static CSimulationTool*	Create() { return new CSimulationTool(); }
};

NS_END
