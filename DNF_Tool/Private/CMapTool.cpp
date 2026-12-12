#include "pch.h"
#include "CMapTool.h"
#include "CToolViewport.h"

// SharedLib 타입은 Shared::를 붙여 쓴다 (엔진에도 같은 이름 타입이 있어 USING(Shared)를 하지 않는다, SHARED.md 1절)

USING(Tool)

namespace
{
	// 창 이름은 툴마다 달라야 한다 (TOOL.md 6절)
	constexpr const char*	WINDOW_SCENE	= "Scene##Map";
	constexpr const char*	WINDOW_PANEL	= "맵##Map";

	// 화면 맞춤 시 백버퍼 가장자리에 남기는 여백 (게임 픽셀)
	constexpr float			VIEW_MARGIN			= 50.f;
	// 휠 한 칸에 바뀌는 배율
	constexpr float			ZOOM_STEP			= 1.15f;
	// 칸이 화면에서 이보다 작으면 칸 테두리를 그리지 않는다 (게임 픽셀. 선이 칸을 덮어 색이 안 보인다)
	constexpr float			MIN_CELL_FOR_LINES	= 4.f;
	// 새 맵 크기 한도 (입력 실수로 너무 큰 배열을 만들지 않게)
	constexpr int32			MAX_GRID_CELLS		= 1000;

	// 색은 Simulation 탭과 같게 둔다 (tool-map.md 1단계)
	constexpr ImU32			COLOR_CELL_WALKABLE	= IM_COL32(70, 78, 92, 255);
	constexpr ImU32			COLOR_CELL_BLOCKED	= IM_COL32(150, 70, 60, 255);
	constexpr ImU32			COLOR_CELL_LINE		= IM_COL32(255, 255, 255, 28);
	constexpr ImU32			COLOR_CELL_HOVER	= IM_COL32(255, 230, 90, 160);
	constexpr ImU32			COLOR_AXIS_X		= IM_COL32(230, 90, 90, 255);
	constexpr ImU32			COLOR_AXIS_Y		= IM_COL32(90, 200, 90, 255);
	constexpr ImU32			COLOR_ERROR_TEXT	= IM_COL32(255, 110, 110, 255);
}

HRESULT CMapTool::Initialize(const CToolContext& tContext)
{
	m_pViewport = tContext.pViewport;
	NULLPTR_RETURN_EFAIL(m_pViewport);

	return S_OK;
}

void CMapTool::Fit_ViewToGrid()
{
	m_tView = MAP_VIEW{};

	const std::optional<Shared::CTileGrid>& optGrid = m_tState.Get_PreviewGrid();
	if (!optGrid.has_value())
		return;

	// 격자 전체가 여백 안에 들어오는 가장 큰 배율로, 가운데 정렬한다
	const Shared::VEC2 vOrigin = optGrid->Get_Origin();
	const float fWorldWidth = optGrid->Get_Width() * optGrid->Get_TileSize();
	const float fWorldHeight = optGrid->Get_Height() * optGrid->Get_TileSize();
	const float fScaleX = (static_cast<float>(TOOL_WINCX) - VIEW_MARGIN * 2.f) / fWorldWidth;
	const float fScaleY = (static_cast<float>(TOOL_WINCY) - VIEW_MARGIN * 2.f) / fWorldHeight;
	m_tView.fScale = std::clamp((std::min)(fScaleX, fScaleY), MAP_VIEW::MIN_SCALE, MAP_VIEW::MAX_SCALE);
	m_tView.vOffset.x = floorf((static_cast<float>(TOOL_WINCX) - fWorldWidth * m_tView.fScale) * 0.5f) - vOrigin.fX * m_tView.fScale;
	m_tView.vOffset.y = floorf((static_cast<float>(TOOL_WINCY) - fWorldHeight * m_tView.fScale) * 0.5f) - vOrigin.fY * m_tView.fScale;
}

ImVec2 CMapTool::World_To_Screen(const Shared::VEC2& vWorld) const
{
	ImVec2 vScreen{};
	m_pViewport->Game_To_Screen(m_tView.World_To_Game(vWorld), &vScreen);
	return vScreen;
}

void CMapTool::Draw_Windows()
{
	m_pViewport->Draw_Window(WINDOW_SCENE);

	// 마우스는 Scene 이미지 영역이 정해진 뒤(Draw_Window 다음)에 구한다.
	// 보기 조작으로 배율이 바뀌면 월드 좌표를 다시 구해야 하므로, 조작을 먼저 하고 월드 좌표는 그 뒤에 구한다
	MAP_MOUSE tMouse{};
	tMouse.bInScene = m_pViewport->Get_MouseInGame(&tMouse.vGame);

	Handle_ViewInput(tMouse);
	if (tMouse.bInScene)
		tMouse.vWorld = m_tView.Game_To_World(tMouse.vGame);

	Draw_SceneOverlay(tMouse);
	Draw_PanelWindow(tMouse);
}

void CMapTool::Handle_ViewInput(const MAP_MOUSE& tMouse)
{
	const bool bOverScene = m_pViewport->Is_Hovered() && tMouse.bInScene;

	// 팬: 누르기 시작한 곳이 Scene 이미지 위일 때만 받는다 (패널에서 시작한 드래그가 넘어오지 않게)
	if (bOverScene && ImGui::IsMouseClicked(ImGuiMouseButton_Middle))
	{
		m_bPanning = true;
		m_vPanLastGame = tMouse.vGame;
	}
	if (m_bPanning)
	{
		if (!ImGui::IsMouseDown(ImGuiMouseButton_Middle))
		{
			m_bPanning = false;
		}
		else if (tMouse.bInScene)	// 드래그 중 이미지 밖으로 나가면 멈춰 있다가 돌아오면 이어서 민다
		{
			// 게임 픽셀은 보기와 무관한 화면 좌표라, 지난 프레임과의 차이만큼 그대로 민다
			m_tView.Pan(XMFLOAT2(tMouse.vGame.x - m_vPanLastGame.x, tMouse.vGame.y - m_vPanLastGame.y));
			m_vPanLastGame = tMouse.vGame;
		}
	}

	// 줌: 마우스 아래 지점을 기준으로
	const float fWheel = ImGui::GetIO().MouseWheel;
	if (bOverScene && 0.f != fWheel)
		m_tView.Zoom_At(tMouse.vGame, powf(ZOOM_STEP, fWheel));
}

void CMapTool::Draw_SceneOverlay(const MAP_MOUSE& tMouse) const
{
	// 같은 이름으로 Begin하면 ImGui는 이미 그린 창에 이어서 그린다
	if (ImGui::Begin(WINDOW_SCENE))
	{
		ImVec2 vImageMin{}, vImageMax{};
		if (m_pViewport->Game_To_Screen(XMFLOAT2(0.f, 0.f), &vImageMin)
			&& m_pViewport->Game_To_Screen(XMFLOAT2(static_cast<float>(TOOL_WINCX), static_cast<float>(TOOL_WINCY)), &vImageMax))
		{
			ImDrawList* pDrawList = ImGui::GetWindowDrawList();
			pDrawList->PushClipRect(vImageMin, vImageMax, true);	// 이미지 밖(레터박스)으로 나가지 않게
			Draw_Grid(pDrawList, tMouse);
			pDrawList->PopClipRect();
		}
	}
	ImGui::End();
}

void CMapTool::Draw_Grid(ImDrawList* pDrawList, const MAP_MOUSE& tMouse) const
{
	const std::optional<Shared::CTileGrid>& optGrid = m_tState.Get_PreviewGrid();
	if (!optGrid.has_value())
		return;

	// 칸: 막힘 여부·영역 모두 CTileGrid에 묻는다 (툴이 직접 계산하지 않는다)
	const bool bDrawLines = optGrid->Get_TileSize() * m_tView.fScale >= MIN_CELL_FOR_LINES;
	for (int32 y = 0; y < optGrid->Get_Height(); ++y)
	{
		for (int32 x = 0; x < optGrid->Get_Width(); ++x)
		{
			const Shared::CELL_COORD tCell{ x, y };
			const Shared::AABB2 tBox = optGrid->Get_CellBox(tCell);
			const ImVec2 vMin = World_To_Screen(tBox.vMin);
			const ImVec2 vMax = World_To_Screen(tBox.vMax);
			pDrawList->AddRectFilled(vMin, vMax, optGrid->Is_Blocked(tCell) ? COLOR_CELL_BLOCKED : COLOR_CELL_WALKABLE);
			if (bDrawLines)
				pDrawList->AddRect(vMin, vMax, COLOR_CELL_LINE);
		}
	}

	// 마우스 아래 칸 (격자 밖이어도 칸 테두리를 보여 준다)
	if (tMouse.bInScene)
	{
		const Shared::AABB2 tBox = optGrid->Get_CellBox(optGrid->Get_Cell(tMouse.vWorld));
		pDrawList->AddRect(World_To_Screen(tBox.vMin), World_To_Screen(tBox.vMax), COLOR_CELL_HOVER, 0.f, 0, 2.f);
	}

	// 0번 칸(왼쪽 위)의 축: +x 오른쪽, +y 아래(깊이)
	const Shared::VEC2 vGridOrigin = optGrid->Get_Origin();
	const float fAxisLength = optGrid->Get_TileSize() * 2.f;
	const ImVec2 vOrigin = World_To_Screen(vGridOrigin);
	const ImVec2 vAxisX = World_To_Screen(Shared::VEC2{ vGridOrigin.fX + fAxisLength, vGridOrigin.fY });
	const ImVec2 vAxisY = World_To_Screen(Shared::VEC2{ vGridOrigin.fX, vGridOrigin.fY + fAxisLength });
	pDrawList->AddLine(vOrigin, vAxisX, COLOR_AXIS_X, 2.f);
	pDrawList->AddLine(vOrigin, vAxisY, COLOR_AXIS_Y, 2.f);
	pDrawList->AddText(ImVec2(vAxisX.x + 3.f, vAxisX.y - 7.f), COLOR_AXIS_X, "+x");
	pDrawList->AddText(ImVec2(vAxisY.x + 3.f, vAxisY.y), COLOR_AXIS_Y, "+y");
}

void CMapTool::Draw_PanelWindow(const MAP_MOUSE& tMouse)
{
	if (ImGui::Begin(WINDOW_PANEL))
	{
		Draw_NewMapPanel();
		Draw_GridInfoPanel(tMouse);
		Draw_ViewPanel();
	}
	ImGui::End();
}

void CMapTool::Draw_NewMapPanel()
{
	ImGui::SeparatorText("새 맵");

	// 입력값은 패널 상태다. "만들기"를 눌렀을 때만 상태(문서)에 넘긴다
	ImGui::DragInt("가로 칸 수", &m_tNewMapDesc.iWidth, 0.2f, 1, MAX_GRID_CELLS);
	ImGui::DragInt("세로 칸 수", &m_tNewMapDesc.iHeight, 0.2f, 1, MAX_GRID_CELLS);
	ImGui::DragFloat("칸 크기", &m_tNewMapDesc.fTileSize, 0.5f, 1.f, 1000.f, "%.1f");
	ImGui::DragFloat2("origin (x, y)", &m_tNewMapDesc.vOrigin.fX, 1.f, 0.f, 0.f, "%.1f");

	// Drag 위젯은 Ctrl+클릭 직접 입력으로 범위를 넘을 수 있어 넘기기 전에 자른다
	m_tNewMapDesc.iWidth = std::clamp(m_tNewMapDesc.iWidth, 1, MAX_GRID_CELLS);
	m_tNewMapDesc.iHeight = std::clamp(m_tNewMapDesc.iHeight, 1, MAX_GRID_CELLS);

	if (ImGui::Button("만들기 (전부 이동 가능)"))
	{
		m_tState.Create_NewMap(m_tNewMapDesc);
		Fit_ViewToGrid();
	}
}

void CMapTool::Draw_GridInfoPanel(const MAP_MOUSE& tMouse) const
{
	const MAP_DOCUMENT& tDocument = m_tState.Get_Document();
	const std::optional<Shared::CTileGrid>& optGrid = m_tState.Get_PreviewGrid();

	ImGui::SeparatorText("격자");
	if (!tDocument.Has_Map())
	{
		ImGui::TextDisabled("맵이 없습니다. 위에서 새 맵을 만드세요.");
		return;
	}
	if (!optGrid.has_value())
	{
		ImGui::PushStyleColor(ImGuiCol_Text, COLOR_ERROR_TEXT);
		ImGui::TextWrapped("격자 생성 실패: %s", m_tState.Get_GridError().c_str());
		ImGui::PopStyleColor();
		return;
	}

	ImGui::Text("%d × %d칸, 칸 한 변 %.1f", optGrid->Get_Width(), optGrid->Get_Height(), optGrid->Get_TileSize());
	ImGui::Text("origin(월드): %.1f, %.1f", optGrid->Get_Origin().fX, optGrid->Get_Origin().fY);

	ImGui::SeparatorText("마우스");
	if (!tMouse.bInScene)
	{
		ImGui::TextUnformatted("Scene 밖");
		return;
	}

	ImGui::Text("월드: %.1f, %.1f", tMouse.vWorld.fX, tMouse.vWorld.fY);
	const Shared::CELL_COORD tCell = optGrid->Get_Cell(tMouse.vWorld);
	const bool bOutside = tCell.iX < 0 || tCell.iX >= optGrid->Get_Width() || tCell.iY < 0 || tCell.iY >= optGrid->Get_Height();
	ImGui::Text("칸: (%d, %d)  %s", tCell.iX, tCell.iY,
				bOutside ? "격자 밖 (막힘)" : (optGrid->Is_Blocked(tCell) ? "막힘" : "이동 가능"));
}

void CMapTool::Draw_ViewPanel()
{
	ImGui::SeparatorText("보기");
	ImGui::TextDisabled("Scene: 가운데 버튼 드래그 = 이동, 휠 = 확대·축소");
	ImGui::Text("배율: %.2f  원점(게임 픽셀): %.0f, %.0f", m_tView.fScale, m_tView.vOffset.x, m_tView.vOffset.y);
	if (ImGui::Button("화면에 맞춤"))
		Fit_ViewToGrid();
}

void CMapTool::Build_DefaultLayout(ImGuiID iDockspaceID)
{
	// 왼쪽 75% Scene, 오른쪽 25% 패널
	ImGuiID iRightID = 0;
	ImGuiID iCenterID = 0;
	ImGui::DockBuilderSplitNode(iDockspaceID, ImGuiDir_Right, 0.25f, &iRightID, &iCenterID);
	ImGui::DockBuilderDockWindow(WINDOW_SCENE, iCenterID);
	ImGui::DockBuilderDockWindow(WINDOW_PANEL, iRightID);
}
