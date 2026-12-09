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

	// 모드 이름 표 (SIMULATION_MODE 순서)
	constexpr const char*	MODE_NAMES[] = { "레이 대 박스", "박스 스윕", "격자 스윕", "이동과 슬라이드" };
	static_assert(std::size(MODE_NAMES) == static_cast<size_t>(SIMULATION_MODE::END));

	// 화면 맞춤 시 백버퍼 가장자리에 남기는 여백 (게임 픽셀)
	constexpr float			VIEW_MARGIN			= 50.f;
	// 법선 화살표 길이 (월드 픽셀)
	constexpr float			NORMAL_LENGTH		= 30.f;

	constexpr ImU32			COLOR_CELL_WALKABLE	= IM_COL32(70, 78, 92, 255);
	constexpr ImU32			COLOR_CELL_BLOCKED	= IM_COL32(150, 70, 60, 255);
	constexpr ImU32			COLOR_CELL_LINE		= IM_COL32(255, 255, 255, 28);
	constexpr ImU32			COLOR_CELL_HOVER	= IM_COL32(255, 230, 90, 160);
	constexpr ImU32			COLOR_AXIS_X		= IM_COL32(230, 90, 90, 255);
	constexpr ImU32			COLOR_AXIS_Y		= IM_COL32(90, 200, 90, 255);

	constexpr ImU32			COLOR_OBSTACLE		= IM_COL32(235, 235, 235, 255);		// 장애물 박스
	constexpr ImU32			COLOR_INPUT			= IM_COL32(90, 200, 255, 255);		// 입력 (시작·끝·이동 벡터)
	constexpr ImU32			COLOR_HIT			= IM_COL32(255, 220, 60, 255);		// 닿은 지점·닿은 위치 박스
	constexpr ImU32			COLOR_NORMAL		= IM_COL32(255, 90, 220, 255);		// 법선
	constexpr ImU32			COLOR_PATH			= IM_COL32(255, 150, 50, 255);		// 슬라이드 실제 경로·최종 박스
	constexpr ImU32			COLOR_ERROR_TEXT	= IM_COL32(255, 110, 110, 255);
	constexpr ImU32			COLOR_HIT_TEXT		= IM_COL32(255, 220, 60, 255);

	Shared::VEC2 Add(const Shared::VEC2& vA, const Shared::VEC2& vB)		{ return Shared::VEC2{ vA.fX + vB.fX, vA.fY + vB.fY }; }
	Shared::VEC2 Sub(const Shared::VEC2& vA, const Shared::VEC2& vB)		{ return Shared::VEC2{ vA.fX - vB.fX, vA.fY - vB.fY }; }
	Shared::VEC2 Scale(const Shared::VEC2& vA, float fScale)				{ return Shared::VEC2{ vA.fX * fScale, vA.fY * fScale }; }
	Shared::VEC2 Center(const Shared::AABB2& tBox)							{ return Scale(Add(tBox.vMin, tBox.vMax), 0.5f); }
	Shared::VEC2 Size(const Shared::AABB2& tBox)							{ return Sub(tBox.vMax, tBox.vMin); }

	void Draw_Arrow(ImDrawList* pDrawList, const ImVec2& vFrom, const ImVec2& vTo, ImU32 iColor, float fThickness = 2.f)
	{
		pDrawList->AddLine(vFrom, vTo, iColor, fThickness);

		const float fDX = vTo.x - vFrom.x;
		const float fDY = vTo.y - vFrom.y;
		const float fLength = sqrtf(fDX * fDX + fDY * fDY);
		if (fLength < 1.f)
			return;

		// 화살촉: 끝점에서 뒤로 8픽셀, 좌우 4픽셀
		const float fUX = fDX / fLength;
		const float fUY = fDY / fLength;
		const ImVec2 vBack(vTo.x - fUX * 8.f, vTo.y - fUY * 8.f);
		pDrawList->AddTriangleFilled(vTo, ImVec2(vBack.x - fUY * 4.f, vBack.y + fUX * 4.f), ImVec2(vBack.x + fUY * 4.f, vBack.y - fUX * 4.f), iColor);
	}

	void Draw_DashedLine(ImDrawList* pDrawList, const ImVec2& vFrom, const ImVec2& vTo, ImU32 iColor)
	{
		constexpr float fDash = 6.f;
		const float fDX = vTo.x - vFrom.x;
		const float fDY = vTo.y - vFrom.y;
		const float fLength = sqrtf(fDX * fDX + fDY * fDY);
		if (fLength < 1.f)
			return;

		for (float fStart = 0.f; fStart < fLength; fStart += fDash * 2.f)
		{
			const float fEnd = (std::min)(fStart + fDash, fLength);
			pDrawList->AddLine(ImVec2(vFrom.x + fDX * fStart / fLength, vFrom.y + fDY * fStart / fLength),
							   ImVec2(vFrom.x + fDX * fEnd / fLength, vFrom.y + fDY * fEnd / fLength), iColor);
		}
	}

	void Draw_DashedRect(ImDrawList* pDrawList, const ImVec2& vMin, const ImVec2& vMax, ImU32 iColor)
	{
		Draw_DashedLine(pDrawList, vMin, ImVec2(vMax.x, vMin.y), iColor);
		Draw_DashedLine(pDrawList, ImVec2(vMax.x, vMin.y), vMax, iColor);
		Draw_DashedLine(pDrawList, vMax, ImVec2(vMin.x, vMax.y), iColor);
		Draw_DashedLine(pDrawList, ImVec2(vMin.x, vMax.y), vMin, iColor);
	}

	// VEC2 두 칸을 DragFloat2로 고친다 (VEC2는 float 두 개가 연속인 구조체)
	bool Drag_Vec2(const char* pLabel, Shared::VEC2& vValue, float fMin = 0.f, float fMax = 0.f)
	{
		return ImGui::DragFloat2(pLabel, &vValue.fX, 1.f, fMin, fMax, "%.1f");
	}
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

ImVec2 CSimulationTool::World_To_Screen(const Shared::VEC2& vWorld) const
{
	ImVec2 vScreen{};
	m_pViewport->Game_To_Screen(m_tView.World_To_Game(vWorld), &vScreen);
	return vScreen;
}

void CSimulationTool::Draw_Windows()
{
	m_pViewport->Draw_Window(WINDOW_SCENE);

	// 마우스는 Scene 이미지 영역이 정해진 뒤(Draw_Window 다음)에 구한다
	SIMULATION_MOUSE tMouse{};
	tMouse.bInScene = m_pViewport->Get_MouseInGame(&tMouse.vGame);
	if (tMouse.bInScene)
		tMouse.vWorld = m_tView.Game_To_World(tMouse.vGame);

	Handle_SceneInput(tMouse);
	Draw_SceneOverlay(tMouse);
	Draw_PanelWindow(tMouse);
}

void CSimulationTool::Handle_SceneInput(const SIMULATION_MOUSE& tMouse)
{
	// 누르기 시작한 곳이 Scene 이미지 위일 때만 받는다 (패널에서 시작한 드래그가 넘어오지 않게)
	if (m_pViewport->Is_Hovered() && tMouse.bInScene)
	{
		if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
			m_iDragButton = ImGuiMouseButton_Left;
		else if (ImGui::IsMouseClicked(ImGuiMouseButton_Right))
			m_iDragButton = ImGuiMouseButton_Right;
	}

	if (m_iDragButton < 0)
		return;

	if (!ImGui::IsMouseDown(m_iDragButton))
	{
		m_iDragButton = -1;
		return;
	}

	// 드래그 중 이미지 밖으로 나가면 마지막 위치를 유지한다
	if (!tMouse.bInScene)
		return;

	SIMULATION_QUERY_INPUT tInput = m_tState.Get_Input();
	if (ImGuiMouseButton_Left == m_iDragButton)
		tInput.vStart = tMouse.vWorld;
	else
		tInput.vEnd = tMouse.vWorld;
	m_tState.Set_Input(tInput);
}

void CSimulationTool::Draw_SceneOverlay(const SIMULATION_MOUSE& tMouse)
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

			switch (m_tState.Get_Mode())
			{
			case SIMULATION_MODE::RAY_BOX:		Draw_RayBox(pDrawList);		break;
			case SIMULATION_MODE::SWEEP_BOX:
			case SIMULATION_MODE::SWEEP_GRID:	Draw_SweepQuery(pDrawList);	break;
			case SIMULATION_MODE::MOVE_SLIDE:	Draw_MoveSlide(pDrawList);	break;
			default:															break;
			}

			pDrawList->PopClipRect();
		}
	}
	ImGui::End();
}

void CSimulationTool::Draw_Grid(ImDrawList* pDrawList, const SIMULATION_MOUSE& tMouse) const
{
	const std::optional<Shared::CTileGrid>& optGrid = m_tState.Get_Grid();
	if (!optGrid.has_value())
		return;

	// 칸: 막힘 여부·영역 모두 CTileGrid에 묻는다 (툴이 직접 계산하지 않는다)
	for (int32 y = 0; y < optGrid->Get_Height(); ++y)
	{
		for (int32 x = 0; x < optGrid->Get_Width(); ++x)
		{
			const Shared::CELL_COORD tCell{ x, y };
			const Shared::AABB2 tBox = optGrid->Get_CellBox(tCell);
			const ImVec2 vMin = World_To_Screen(tBox.vMin);
			const ImVec2 vMax = World_To_Screen(tBox.vMax);
			pDrawList->AddRectFilled(vMin, vMax, optGrid->Is_Blocked(tCell) ? COLOR_CELL_BLOCKED : COLOR_CELL_WALKABLE);
			pDrawList->AddRect(vMin, vMax, COLOR_CELL_LINE);
		}
	}

	// 마우스 아래 칸 (격자 밖이어도 칸 테두리를 보여 준다)
	if (tMouse.bInScene)
	{
		const Shared::AABB2 tBox = optGrid->Get_CellBox(optGrid->Get_Cell(tMouse.vWorld));
		pDrawList->AddRect(World_To_Screen(tBox.vMin), World_To_Screen(tBox.vMax), COLOR_CELL_HOVER, 0.f, 0, 2.f);
	}

	// 격자 원점과 축: +x 오른쪽, +y 아래(깊이)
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

void CSimulationTool::Draw_RayBox(ImDrawList* pDrawList) const
{
	const SIMULATION_QUERY_INPUT& tInput = m_tState.Get_Input();
	const SIMULATION_QUERY_RESULT& tResult = m_tState.Get_Result();

	const Shared::AABB2 tObstacle = Make_Box(tInput.vObstacleCenter, tInput.vObstacleSize);
	pDrawList->AddRect(World_To_Screen(tObstacle.vMin), World_To_Screen(tObstacle.vMax), COLOR_OBSTACLE, 0.f, 0, 2.f);

	const ImVec2 vStart = World_To_Screen(tInput.vStart);
	const ImVec2 vEnd = World_To_Screen(tInput.vEnd);
	Draw_Arrow(pDrawList, vStart, vEnd, COLOR_INPUT);
	pDrawList->AddCircleFilled(vStart, 4.f, COLOR_INPUT);

	if (tResult.optHit.has_value())
	{
		// 닿은 지점 = 시작 + 이동량 * t (결과를 화면에 놓을 뿐, 충돌 계산이 아니다)
		const Shared::VEC2 vHit = Add(tInput.vStart, Scale(Sub(tInput.vEnd, tInput.vStart), tResult.optHit->fT));
		const ImVec2 vHitScreen = World_To_Screen(vHit);
		pDrawList->AddCircleFilled(vHitScreen, 5.f, COLOR_HIT);
		Draw_Arrow(pDrawList, vHitScreen, World_To_Screen(Add(vHit, Scale(tResult.optHit->vNormal, NORMAL_LENGTH))), COLOR_NORMAL);
	}
}

void CSimulationTool::Draw_SweepQuery(ImDrawList* pDrawList) const
{
	const SIMULATION_QUERY_INPUT& tInput = m_tState.Get_Input();
	const SIMULATION_QUERY_RESULT& tResult = m_tState.Get_Result();

	// 박스 스윕만 장애물 박스가 있다. 격자 스윕의 장애물은 막힌 칸
	if (SIMULATION_MODE::SWEEP_BOX == m_tState.Get_Mode())
	{
		const Shared::AABB2 tObstacle = Make_Box(tInput.vObstacleCenter, tInput.vObstacleSize);
		pDrawList->AddRect(World_To_Screen(tObstacle.vMin), World_To_Screen(tObstacle.vMax), COLOR_OBSTACLE, 0.f, 0, 2.f);
	}

	// 이동 전 박스(실선), 이동 끝 박스(점선), 중심 이동 벡터
	const Shared::AABB2 tStartBox = Make_Box(tInput.vStart, tInput.vMoverSize);
	const Shared::AABB2 tEndBox = Make_Box(tInput.vEnd, tInput.vMoverSize);
	pDrawList->AddRect(World_To_Screen(tStartBox.vMin), World_To_Screen(tStartBox.vMax), COLOR_INPUT, 0.f, 0, 2.f);
	Draw_DashedRect(pDrawList, World_To_Screen(tEndBox.vMin), World_To_Screen(tEndBox.vMax), COLOR_INPUT);
	Draw_Arrow(pDrawList, World_To_Screen(tInput.vStart), World_To_Screen(tInput.vEnd), COLOR_INPUT, 1.f);

	if (tResult.optHit.has_value())
	{
		// 닿은 위치의 박스 = 이동 전 박스를 이동량 * t 만큼 옮긴 것
		const Shared::VEC2 vHitCenter = Add(tInput.vStart, Scale(Sub(tInput.vEnd, tInput.vStart), tResult.optHit->fT));
		const Shared::AABB2 tHitBox = Make_Box(vHitCenter, tInput.vMoverSize);
		pDrawList->AddRect(World_To_Screen(tHitBox.vMin), World_To_Screen(tHitBox.vMax), COLOR_HIT, 0.f, 0, 2.f);

		// 법선은 닿은 면(이동하는 박스 쪽에서 보면 법선 반대편 면)의 가운데에서 그린다
		const Shared::VEC2& vNormal = tResult.optHit->vNormal;
		const Shared::VEC2 vFace = Sub(vHitCenter, Shared::VEC2{ vNormal.fX * tInput.vMoverSize.fX * 0.5f, vNormal.fY * tInput.vMoverSize.fY * 0.5f });
		Draw_Arrow(pDrawList, World_To_Screen(vFace), World_To_Screen(Add(vFace, Scale(vNormal, NORMAL_LENGTH))), COLOR_NORMAL);
	}
}

void CSimulationTool::Draw_MoveSlide(ImDrawList* pDrawList) const
{
	const SIMULATION_QUERY_INPUT& tInput = m_tState.Get_Input();
	const SIMULATION_QUERY_RESULT& tResult = m_tState.Get_Result();

	// 원래 이동: 이동 전 박스(실선), 원래 목표 박스(점선), 원래 이동 벡터
	const Shared::AABB2 tStartBox = Make_Box(tInput.vStart, tInput.vMoverSize);
	const Shared::AABB2 tEndBox = Make_Box(tInput.vEnd, tInput.vMoverSize);
	pDrawList->AddRect(World_To_Screen(tStartBox.vMin), World_To_Screen(tStartBox.vMax), COLOR_INPUT, 0.f, 0, 2.f);
	Draw_DashedRect(pDrawList, World_To_Screen(tEndBox.vMin), World_To_Screen(tEndBox.vMax), COLOR_INPUT);
	Draw_Arrow(pDrawList, World_To_Screen(tInput.vStart), World_To_Screen(tInput.vEnd), COLOR_INPUT, 1.f);

	if (!tResult.bRan)
		return;

	// 실제 경로: 시작 중심 → 반복마다 닿은 중심(vContacts) → 최종 박스 중심
	const Shared::MOVE_RESULT& tMove = tResult.tMove;
	const int32 iHitCount = std::clamp(tMove.iHitCount, 0, Shared::MAX_SLIDE_ITERATIONS);
	ImVec2 vPrev = World_To_Screen(tInput.vStart);
	for (int32 i = 0; i < iHitCount; ++i)
	{
		const ImVec2 vContact = World_To_Screen(tMove.vContacts[i]);
		pDrawList->AddLine(vPrev, vContact, COLOR_PATH, 2.f);
		pDrawList->AddCircleFilled(vContact, 4.f, COLOR_HIT);
		Draw_Arrow(pDrawList, vContact, World_To_Screen(Add(tMove.vContacts[i], Scale(tMove.vNormals[i], NORMAL_LENGTH))), COLOR_NORMAL);
		vPrev = vContact;
	}
	const ImVec2 vFinalCenter = World_To_Screen(Center(tMove.tBox));
	pDrawList->AddLine(vPrev, vFinalCenter, COLOR_PATH, 2.f);

	pDrawList->AddRect(World_To_Screen(tMove.tBox.vMin), World_To_Screen(tMove.tBox.vMax), COLOR_PATH, 0.f, 0, 2.f);
}

void CSimulationTool::Draw_PanelWindow(const SIMULATION_MOUSE& tMouse)
{
	if (ImGui::Begin(WINDOW_PANEL))
	{
		Draw_QueryPanel();
		Draw_ResultPanel();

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

void CSimulationTool::Draw_QueryPanel()
{
	ImGui::SeparatorText("모드");
	const SIMULATION_MODE eCurrentMode = m_tState.Get_Mode();
	for (size_t i = 0; i < std::size(MODE_NAMES); ++i)
	{
		const SIMULATION_MODE eMode = static_cast<SIMULATION_MODE>(i);
		if (ImGui::RadioButton(MODE_NAMES[i], eCurrentMode == eMode))
			m_tState.Set_Mode(eMode);
		if (i % 2 == 0)
			ImGui::SameLine();
	}

	ImGui::SeparatorText("입력");
	ImGui::TextDisabled("Scene: 왼쪽 클릭·드래그 = 시작, 오른쪽 = 끝");

	const SIMULATION_MODE eMode = m_tState.Get_Mode();
	const bool bRayMode = SIMULATION_MODE::RAY_BOX == eMode;
	const bool bHasObstacle = bRayMode || SIMULATION_MODE::SWEEP_BOX == eMode;

	// 입력은 복사본을 고친 뒤 상태에 넘긴다 (상태가 질의를 다시 실행한다)
	SIMULATION_QUERY_INPUT tInput = m_tState.Get_Input();
	bool bChanged = false;
	bChanged |= Drag_Vec2(bRayMode ? "시작점" : "박스 중심", tInput.vStart);
	bChanged |= Drag_Vec2(bRayMode ? "끝점" : "목표 중심", tInput.vEnd);
	if (!bRayMode)
		bChanged |= Drag_Vec2("박스 크기 (w, d)", tInput.vMoverSize, 1.f, 1000.f);
	if (bHasObstacle)
	{
		bChanged |= Drag_Vec2("장애물 중심", tInput.vObstacleCenter);
		bChanged |= Drag_Vec2("장애물 크기", tInput.vObstacleSize, 1.f, 1000.f);
	}

	if (bChanged)
		m_tState.Set_Input(tInput);
}

void CSimulationTool::Draw_ResultPanel() const
{
	const SIMULATION_QUERY_RESULT& tResult = m_tState.Get_Result();

	ImGui::SeparatorText("결과");
	if (!tResult.bRan)
	{
		ImGui::PushStyleColor(ImGuiCol_Text, COLOR_ERROR_TEXT);
		ImGui::TextUnformatted("격자가 없어 실행하지 않음");
		ImGui::PopStyleColor();
		return;
	}

	if (SIMULATION_MODE::MOVE_SLIDE != m_tState.Get_Mode())
	{
		if (tResult.optHit.has_value())
		{
			ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(COLOR_HIT_TEXT), "닿음");
			ImGui::Text("t = %.4f", tResult.optHit->fT);
			ImGui::Text("법선 = (%.2f, %.2f)", tResult.optHit->vNormal.fX, tResult.optHit->vNormal.fY);
		}
		else
		{
			ImGui::TextUnformatted("닿지 않음");
		}

		if (SIMULATION_MODE::SWEEP_GRID == m_tState.Get_Mode())
			ImGui::TextDisabled("검사 칸 범위·닿은 칸: SharedLib 함수 추가 후 표시");
		return;
	}

	// 이동과 슬라이드
	const Shared::MOVE_RESULT& tMove = tResult.tMove;
	ImGui::Text("iHitCount = %d", tMove.iHitCount);
	const int32 iHitCount = std::clamp(tMove.iHitCount, 0, Shared::MAX_SLIDE_ITERATIONS);
	for (int32 i = 0; i < iHitCount; ++i)
	{
		ImGui::Text("  [%d] 접촉 (%.2f, %.2f)  법선 (%.2f, %.2f)", i,
					tMove.vContacts[i].fX, tMove.vContacts[i].fY, tMove.vNormals[i].fX, tMove.vNormals[i].fY);
	}

	const Shared::VEC2 vFinalCenter = Center(tMove.tBox);
	const Shared::VEC2 vFinalSize = Size(tMove.tBox);
	ImGui::Text("최종 중심 = (%.2f, %.2f)", vFinalCenter.fX, vFinalCenter.fY);
	ImGui::Text("최종 크기 = (%.2f, %.2f)", vFinalSize.fX, vFinalSize.fY);

	// 빈 구현은 MOVE_RESULT{}를 돌려줘 박스가 (0,0) 크기 0이 된다. 결과를 보는 사람이 알아보도록 표시만 한다
	const SIMULATION_QUERY_INPUT& tInput = m_tState.Get_Input();
	if (fabsf(vFinalSize.fX - tInput.vMoverSize.fX) > 0.01f || fabsf(vFinalSize.fY - tInput.vMoverSize.fY) > 0.01f)
	{
		ImGui::PushStyleColor(ImGuiCol_Text, COLOR_ERROR_TEXT);
		ImGui::TextWrapped("최종 박스 크기가 입력과 다름 (빈 구현이면 정상)");
		ImGui::PopStyleColor();
	}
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
