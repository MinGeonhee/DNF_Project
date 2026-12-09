#pragma once

#include "CToolBase.h"

NS_BEGIN(Tool)
FD CToolViewport;

// Simulation 탭: SharedLib(맵 충돌 등)의 함수를 호출하고 결과를 Scene 창 위에 그린다.
// 계산은 SharedLib만 한다. 이 툴은 호출하고 그리기만 한다 (Docs/Work/tool-simulation.md).
// 1단계: 골격 (탭, Scene 창, 빈 패널, SharedLib 링크 확인)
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
	void					Draw_PanelWindow();

private:
	CToolViewport*			m_pViewport{ nullptr };			// 셸 소유, 빌려 씀
	bool					m_bLinkCheckHit{ false };		// 링크 확인용 Raycast_Box 호출 결과 (빈 구현이면 false)

public:
	static CSimulationTool*	Create() { return new CSimulationTool(); }
};

NS_END
