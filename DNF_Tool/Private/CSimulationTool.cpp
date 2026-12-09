#include "pch.h"
#include "CSimulationTool.h"
#include "CToolViewport.h"

// SharedLib. 엔진에도 RAY_HIT가 있으므로 USING(Shared)를 하지 않고 Shared::를 붙여 쓴다
#include "Collision.h"

USING(Tool)

namespace
{
	// 창 이름은 툴마다 달라야 한다 (TOOL.md 6절)
	constexpr const char*	WINDOW_SCENE	= "Scene##Simulation";
	constexpr const char*	WINDOW_PANEL	= "시뮬레이션##Simulation";
}

HRESULT CSimulationTool::Initialize(const CToolContext& tContext)
{
	m_pViewport = tContext.pViewport;
	NULLPTR_RETURN_EFAIL(m_pViewport);

	// 링크 확인: SharedLib 함수를 한 번 호출한다. (0,0)에서 오른쪽으로 100 가는 선분 대 x∈[40,60] 박스.
	// 구현되면 닿는 값이고, 빈 구현이면 닿지 않음이 나온다. 2단계에서 시뮬 상태로 대체한다
	const Shared::AABB2 tBox{ { 40.f, -10.f }, { 60.f, 10.f } };
	m_bLinkCheckHit = Shared::Raycast_Box({ 0.f, 0.f }, { 100.f, 0.f }, tBox).has_value();

	return S_OK;
}

void CSimulationTool::Draw_Windows()
{
	m_pViewport->Draw_Window(WINDOW_SCENE);
	Draw_PanelWindow();
}

void CSimulationTool::Draw_PanelWindow()
{
	if (ImGui::Begin(WINDOW_PANEL))
	{
		ImGui::TextUnformatted("SharedLib 연결됨");
		ImGui::Text("링크 확인 (Raycast_Box): %s", m_bLinkCheckHit ? "닿음" : "닿지 않음");
	}
	ImGui::End();
}

void CSimulationTool::Build_DefaultLayout(ImGuiID iDockspaceID)
{
	// 왼쪽 75% Scene, 오른쪽 25% 패널
	ImGuiID iRightID = 0;
	ImGuiID iCenterID = 0;
	ImGui::DockBuilderSplitNode(iDockspaceID, ImGuiDir_Right, 0.25f, &iRightID, &iCenterID);
	ImGui::DockBuilderDockWindow(WINDOW_SCENE, iCenterID);
	ImGui::DockBuilderDockWindow(WINDOW_PANEL, iRightID);
}
