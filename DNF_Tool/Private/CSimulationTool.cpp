#include "pch.h"
#include "CSimulationTool.h"
#include "CToolViewport.h"

// SharedLib 타입은 Shared::를 붙여 쓴다 (엔진에도 RAY_HIT 등 같은 이름이 있어 USING(Shared)를 하지 않는다)

USING(Tool)

namespace
{
	// 창 이름은 툴마다 달라야 한다 (TOOL.md 6절)
	constexpr const char*	WINDOW_SCENE	= "Scene##Simulation";
	constexpr const char*	WINDOW_PANEL	= "시뮬레이션##Simulation";

	// 화면 맞춤 시 백버퍼 가장자리에 남기는 여백 (게임 픽셀)
	constexpr float			VIEW_MARGIN			= 50.f;

	constexpr ImU32			COLOR_CELL_WALKABLE	= IM_COL32(70, 78, 92, 255);
	constexpr ImU32			COLOR_CELL_BLOCKED	= IM_COL32(150, 70, 60, 255);
	constexpr ImU32			COLOR_CELL_LINE		= IM_COL32(255, 255, 255, 28);
	constexpr ImU32			COLOR_CELL_HOVER	= IM_COL32(255, 230, 90, 255);
	constexpr ImU32			COLOR_AXIS_X		= IM_COL32(230, 90, 90, 255);
	constexpr ImU32			COLOR_AXIS_Y		= IM_COL32(90, 200, 90, 255);
	constexpr ImU32			COLOR_ERROR_TEXT	= IM_COL32(255, 110, 110, 255);
}

HRESULT CSimulationTool::Initialize(const CToolContext& tContext)
{
	m_pViewport = tContext.pViewport;
	NULLPTR_RETURN_EFAIL(m_pViewport);

	m_tState.Build_TestGrid();
	Fit_ViewToGrid();

	return S_OK;
}

void CSimulationTool::Fit_ViewToGrid()
{
	m_tView = SIMULATION_VIEW{};

	const std::optional<Shared::CTileGrid>& optGrid = m_tState.Get_Grid();
	if (!optGrid.has_value())
		return;

	// 격자 전체가 여백 안에 들어오는 가장 큰 배율로, 가운데 정렬한다
	const Shared::VEC2 vOrigin = optGrid->Get_Origin();
	const float fWorldWidth = optGrid->Get_Width() * optGrid->Get_TileSize();
	const float fWorldHeight = optGrid->Get_Height() * optGrid->Get_TileSize();
	const float fScaleX = (static_cast<float>(TOOL_WINCX) - VIEW_MARGIN * 2.f) / fWorldWidth;
	const float fScaleY = (static_cast<float>(TOOL_WINCY) - VIEW_MARGIN * 2.f) / fWorldHeight;
	m_tView.fScale = (std::min)(fScaleX, fScaleY);
	m_tView.vOffset.x = floorf((static_cast<float>(TOOL_WINCX) - fWorldWidth * m_tView.fScale) * 0.5f) - vOrigin.fX * m_tView.fScale;
	m_tView.vOffset.y = floorf((static_cast<float>(TOOL_WINCY) - fWorldHeight * m_tView.fScale) * 0.5f) - vOrigin.fY * m_tView.fScale;
}

void CSimulationTool::Draw_Windows()
{
	m_pViewport->Draw_Window(WINDOW_SCENE);

	// 마우스는 Scene 이미지 영역이 정해진 뒤(Draw_Window 다음)에 구한다
	SIMULATION_MOUSE tMouse{};
	tMouse.bInScene = m_pViewport->Get_MouseInGame(&tMouse.vGame);
	if (tMouse.bInScene)
		tMouse.vWorld = m_tView.Game_To_World(tMouse.vGame);

	Draw_SceneOverlay(tMouse);
	Draw_PanelWindow(tMouse);
}

void CSimulationTool::Draw_SceneOverlay(const SIMULATION_MOUSE& tMouse)
{
	// 같은 이름으로 Begin하면 ImGui는 이미 그린 창에 이어서 그린다
	if (ImGui::Begin(WINDOW_SCENE))
	{
		// 월드 → 게임 픽셀(m_tView) → 화면(뷰포트). 이번 프레임에 이미지가 없으면 그리지 않는다
		auto World_To_Screen = [this](const Shared::VEC2& vWorld, ImVec2* pOut)
		{
			return m_pViewport->Game_To_Screen(m_tView.World_To_Game(vWorld), pOut);
		};

		ImVec2 vImageMin{}, vImageMax{};
		const std::optional<Shared::CTileGrid>& optGrid = m_tState.Get_Grid();
		if (optGrid.has_value()
			&& m_pViewport->Game_To_Screen(XMFLOAT2(0.f, 0.f), &vImageMin)
			&& m_pViewport->Game_To_Screen(XMFLOAT2(static_cast<float>(TOOL_WINCX), static_cast<float>(TOOL_WINCY)), &vImageMax))
		{
			ImDrawList* pDrawList = ImGui::GetWindowDrawList();
			pDrawList->PushClipRect(vImageMin, vImageMax, true);	// 이미지 밖(레터박스)으로 나가지 않게

			// 칸: 막힘 여부·영역 모두 CTileGrid에 묻는다 (툴이 직접 계산하지 않는다)
			for (int32 y = 0; y < optGrid->Get_Height(); ++y)
			{
				for (int32 x = 0; x < optGrid->Get_Width(); ++x)
				{
					const Shared::CELL_COORD tCell{ x, y };
					const Shared::AABB2 tBox = optGrid->Get_CellBox(tCell);
					ImVec2 vMin{}, vMax{};
					World_To_Screen(tBox.vMin, &vMin);
					World_To_Screen(tBox.vMax, &vMax);
					pDrawList->AddRectFilled(vMin, vMax, optGrid->Is_Blocked(tCell) ? COLOR_CELL_BLOCKED : COLOR_CELL_WALKABLE);
					pDrawList->AddRect(vMin, vMax, COLOR_CELL_LINE);
				}
			}

			// 마우스 아래 칸 (격자 밖이어도 칸 테두리를 보여 준다)
			if (tMouse.bInScene)
			{
				const Shared::AABB2 tBox = optGrid->Get_CellBox(optGrid->Get_Cell(tMouse.vWorld));
				ImVec2 vMin{}, vMax{};
				World_To_Screen(tBox.vMin, &vMin);
				World_To_Screen(tBox.vMax, &vMax);
				pDrawList->AddRect(vMin, vMax, COLOR_CELL_HOVER, 0.f, 0, 2.f);
			}

			// 격자 원점과 축: +x 오른쪽, +y 아래(깊이)
			const Shared::VEC2 vGridOrigin = optGrid->Get_Origin();
			const float fAxisLength = optGrid->Get_TileSize() * 2.f;
			ImVec2 vOrigin{}, vAxisX{}, vAxisY{};
			World_To_Screen(vGridOrigin, &vOrigin);
			World_To_Screen(Shared::VEC2{ vGridOrigin.fX + fAxisLength, vGridOrigin.fY }, &vAxisX);
			World_To_Screen(Shared::VEC2{ vGridOrigin.fX, vGridOrigin.fY + fAxisLength }, &vAxisY);
			pDrawList->AddLine(vOrigin, vAxisX, COLOR_AXIS_X, 2.f);
			pDrawList->AddLine(vOrigin, vAxisY, COLOR_AXIS_Y, 2.f);
			pDrawList->AddText(ImVec2(vAxisX.x + 3.f, vAxisX.y - 7.f), COLOR_AXIS_X, "+x");
			pDrawList->AddText(ImVec2(vAxisY.x + 3.f, vAxisY.y), COLOR_AXIS_Y, "+y");

			pDrawList->PopClipRect();
		}
	}
	ImGui::End();
}

void CSimulationTool::Draw_PanelWindow(const SIMULATION_MOUSE& tMouse)
{
	if (ImGui::Begin(WINDOW_PANEL))
	{
		const std::optional<Shared::CTileGrid>& optGrid = m_tState.Get_Grid();

		ImGui::SeparatorText("격자");
		if (optGrid.has_value())
		{
			ImGui::Text("%d × %d칸, 칸 한 변 %.0f", optGrid->Get_Width(), optGrid->Get_Height(), optGrid->Get_TileSize());
			ImGui::Text("원점(월드): %.1f, %.1f", optGrid->Get_Origin().fX, optGrid->Get_Origin().fY);
		}
		else
		{
			ImGui::PushStyleColor(ImGuiCol_Text, COLOR_ERROR_TEXT);
			ImGui::TextWrapped("격자 생성 실패: %s", m_tState.Get_GridError().c_str());
			ImGui::PopStyleColor();
		}

		ImGui::SeparatorText("마우스");
		if (tMouse.bInScene)
		{
			ImGui::Text("게임 픽셀: %d, %d", static_cast<int32>(floorf(tMouse.vGame.x)), static_cast<int32>(floorf(tMouse.vGame.y)));
			ImGui::Text("월드: %.1f, %.1f", tMouse.vWorld.fX, tMouse.vWorld.fY);
			if (optGrid.has_value())
			{
				const Shared::CELL_COORD tCell = optGrid->Get_Cell(tMouse.vWorld);
				ImGui::Text("칸: (%d, %d)  %s", tCell.iX, tCell.iY, optGrid->Is_Blocked(tCell) ? "막힘" : "이동 가능");
			}
			else
			{
				ImGui::TextUnformatted("칸: (격자 없음)");
			}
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
