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

	// [임시] 테스트 격자 크기. 맵 파일이 생기면 맵에서 읽는다. 격자 내용은 2단계(CTileGrid 구현 후)에서 만든다
	constexpr float			TEST_TILE_SIZE		= 25.f;
	constexpr int32			TEST_GRID_WIDTH		= 40;
	constexpr int32			TEST_GRID_HEIGHT	= 12;

	// 화면 맞춤 시 백버퍼 가장자리에 남기는 여백 (게임 픽셀)
	constexpr float			VIEW_MARGIN			= 50.f;

	constexpr ImU32			COLOR_GRID_BOUNDS	= IM_COL32(160, 160, 170, 255);
	constexpr ImU32			COLOR_AXIS_X		= IM_COL32(230, 90, 90, 255);
	constexpr ImU32			COLOR_AXIS_Y		= IM_COL32(90, 200, 90, 255);
	constexpr ImU32			COLOR_TEXT			= IM_COL32(220, 220, 220, 255);
}

HRESULT CSimulationTool::Initialize(const CToolContext& tContext)
{
	m_pViewport = tContext.pViewport;
	NULLPTR_RETURN_EFAIL(m_pViewport);

	// 테스트 격자 전체가 여백 안에 들어오는 가장 큰 배율로, 가운데 정렬한다
	const float fWorldWidth = TEST_GRID_WIDTH * TEST_TILE_SIZE;
	const float fWorldHeight = TEST_GRID_HEIGHT * TEST_TILE_SIZE;
	const float fScaleX = (static_cast<float>(TOOL_WINCX) - VIEW_MARGIN * 2.f) / fWorldWidth;
	const float fScaleY = (static_cast<float>(TOOL_WINCY) - VIEW_MARGIN * 2.f) / fWorldHeight;
	m_tView.fScale = (std::min)(fScaleX, fScaleY);
	m_tView.vOffset.x = floorf((static_cast<float>(TOOL_WINCX) - fWorldWidth * m_tView.fScale) * 0.5f);
	m_tView.vOffset.y = floorf((static_cast<float>(TOOL_WINCY) - fWorldHeight * m_tView.fScale) * 0.5f);

	// 링크 확인: SharedLib 함수를 한 번 호출한다. (0,0)에서 오른쪽으로 100 가는 선분 대 x∈[40,60] 박스.
	// 구현되면 닿는 값이고, 빈 구현이면 닿지 않음이 나온다. 2단계에서 시뮬 상태로 대체한다
	const Shared::AABB2 tBox{ { 40.f, -10.f }, { 60.f, 10.f } };
	m_bLinkCheckHit = Shared::Raycast_Box({ 0.f, 0.f }, { 100.f, 0.f }, tBox).has_value();

	return S_OK;
}

void CSimulationTool::Draw_Windows()
{
	m_pViewport->Draw_Window(WINDOW_SCENE);
	Draw_SceneOverlay();
	Draw_PanelWindow();
}

void CSimulationTool::Draw_SceneOverlay()
{
	// 같은 이름으로 Begin하면 ImGui는 이미 그린 창에 이어서 그린다
	if (ImGui::Begin(WINDOW_SCENE))
	{
		// 월드 → 게임 픽셀(m_tView) → 화면(뷰포트). 이번 프레임에 이미지가 없으면 그리지 않는다
		auto World_To_Screen = [this](float fX, float fY, ImVec2* pOut)
		{
			return m_pViewport->Game_To_Screen(m_tView.World_To_Game(Shared::VEC2{ fX, fY }), pOut);
		};

		ImVec2 vImageMin{}, vImageMax{};
		if (m_pViewport->Game_To_Screen(XMFLOAT2(0.f, 0.f), &vImageMin)
			&& m_pViewport->Game_To_Screen(XMFLOAT2(static_cast<float>(TOOL_WINCX), static_cast<float>(TOOL_WINCY)), &vImageMax))
		{
			ImDrawList* pDrawList = ImGui::GetWindowDrawList();
			pDrawList->PushClipRect(vImageMin, vImageMax, true);	// 이미지 밖(레터박스)으로 나가지 않게

			// 테스트 격자 범위 (격자가 만들어지기 전 자리 표시)
			ImVec2 vGridMin{}, vGridMax{};
			World_To_Screen(0.f, 0.f, &vGridMin);
			World_To_Screen(TEST_GRID_WIDTH * TEST_TILE_SIZE, TEST_GRID_HEIGHT * TEST_TILE_SIZE, &vGridMax);
			pDrawList->AddRect(vGridMin, vGridMax, COLOR_GRID_BOUNDS);
			pDrawList->AddText(ImVec2(vGridMin.x, vGridMax.y + 4.f), COLOR_TEXT, "테스트 격자 범위 (CTileGrid 구현 전)");

			// 월드 원점과 축: +x 오른쪽, +y 아래(깊이)
			ImVec2 vOrigin{}, vAxisX{}, vAxisY{};
			World_To_Screen(0.f, 0.f, &vOrigin);
			World_To_Screen(TEST_TILE_SIZE * 2.f, 0.f, &vAxisX);
			World_To_Screen(0.f, TEST_TILE_SIZE * 2.f, &vAxisY);
			pDrawList->AddLine(vOrigin, vAxisX, COLOR_AXIS_X, 2.f);
			pDrawList->AddLine(vOrigin, vAxisY, COLOR_AXIS_Y, 2.f);
			pDrawList->AddText(ImVec2(vAxisX.x + 3.f, vAxisX.y - 7.f), COLOR_AXIS_X, "+x");
			pDrawList->AddText(ImVec2(vAxisY.x + 3.f, vAxisY.y), COLOR_AXIS_Y, "+y");

			pDrawList->PopClipRect();
		}
	}
	ImGui::End();
}

void CSimulationTool::Draw_PanelWindow()
{
	if (ImGui::Begin(WINDOW_PANEL))
	{
		ImGui::TextUnformatted("SharedLib 연결됨");
		ImGui::Text("링크 확인 (Raycast_Box): %s", m_bLinkCheckHit ? "닿음" : "닿지 않음");

		ImGui::SeparatorText("마우스");
		XMFLOAT2 vGame{};
		if (m_pViewport->Get_MouseInGame(&vGame))
		{
			const Shared::VEC2 vWorld = m_tView.Game_To_World(vGame);
			ImGui::Text("게임 픽셀: %d, %d", static_cast<int32>(floorf(vGame.x)), static_cast<int32>(floorf(vGame.y)));
			ImGui::Text("월드: %.1f, %.1f", vWorld.fX, vWorld.fY);
			// 칸 좌표는 CTileGrid::Get_Cell로 구한다 (툴이 직접 나누지 않는다). 격자가 생기면 표시
			ImGui::TextUnformatted("칸: (격자 없음)");
		}
		else
		{
			ImGui::TextUnformatted("Scene 밖");
		}

		ImGui::SeparatorText("보기");
		ImGui::Text("배율: %.2f  원점(게임 픽셀): %.0f, %.0f", m_tView.fScale, m_tView.vOffset.x, m_tView.vOffset.y);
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
