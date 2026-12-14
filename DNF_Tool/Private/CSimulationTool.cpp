#include "pch.h"
#include "CSimulationTool.h"
#include "CToolViewport.h"
#include "BossSimPanel.h"

// SharedLib 타입은 Shared::를 붙여 쓴다 (엔진에도 RAY_HIT 등 같은 이름이 있어 USING(Shared)를 하지 않는다)

USING(Tool)

namespace
{
	// 창 이름은 툴마다 달라야 한다 (TOOL.md 6절)
	constexpr const char*	WINDOW_SCENE	= "Scene##Simulation";
	constexpr const char*	WINDOW_PANEL	= "시뮬레이션##Simulation";
	constexpr const char*	WINDOW_BOSS		= "보스 검사##Simulation";
	constexpr const char*	WINDOW_TIMELINE	= "보스 타임라인##Simulation";
	constexpr const char*	WINDOW_ROOM		= "방 이벤트##Simulation";

	// 모드 이름 표 (SIMULATION_MODE 순서)
	constexpr const char*	MODE_NAMES[] = { "레이 대 박스", "박스 스윕", "격자 스윕", "이동과 슬라이드", "Dummy 이동" };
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
	constexpr ImU32			COLOR_CHECK_RANGE		= IM_COL32(90, 200, 255, 40);	// 격자 스윕 검사 범위 (옅게)
	constexpr ImU32			COLOR_CHECK_RANGE_LINE	= IM_COL32(90, 200, 255, 110);
	constexpr ImU32			COLOR_DUMMY			= IM_COL32(120, 240, 140, 255);		// Dummy 박스
	constexpr ImU32			COLOR_TRAIL			= IM_COL32(120, 240, 140, 110);		// Dummy 지나온 경로
	constexpr ImU32			COLOR_CONTACT_FAINT	= IM_COL32(255, 220, 60, 120);		// Dummy: 틱 도중 닿은 순간의 중심
	constexpr ImU32			COLOR_BOSS_FOOT		= IM_COL32(200, 110, 255, 70);		// 보스 발밑 박스 (채움)
	constexpr ImU32			COLOR_BOSS			= IM_COL32(200, 110, 255, 255);		// 보스 발밑 테두리·중심
	constexpr ImU32			COLOR_BOSS_TRAIL	= IM_COL32(200, 110, 255, 120);		// 보스 걸어온 궤적
	constexpr ImU32			COLOR_BOSS_TELEPORT	= IM_COL32(255, 255, 255, 220);		// 순간이동 (점선 화살표)
	constexpr ImU32			COLOR_APPROACH		= IM_COL32(200, 110, 255, 150);		// 접근 거리 원 (점선)
	constexpr ImU32			COLOR_SLOTS[]		= { IM_COL32(90, 200, 255, 255), IM_COL32(255, 170, 60, 255) };	// 슬롯 0·1 플레이어
	static_assert(std::size(COLOR_SLOTS) == Shared::MAX_PLAYERS, "슬롯 색 수가 MAX_PLAYERS와 다르다");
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

	// 점선 원: 둘레를 조각내 하나 걸러 그린다 (ImGui에 점선 원이 없다)
	void Draw_DashedCircle(ImDrawList* pDrawList, const ImVec2& vCenter, float fRadius, ImU32 iColor)
	{
		constexpr int32 iSegments = 48;
		constexpr float fStep = 6.2831853f / static_cast<float>(iSegments);
		for (int32 i = 0; i < iSegments; i += 2)
		{
			const float fA = fStep * static_cast<float>(i);
			const float fB = fA + fStep;
			pDrawList->AddLine(ImVec2(vCenter.x + cosf(fA) * fRadius, vCenter.y + sinf(fA) * fRadius),
							   ImVec2(vCenter.x + cosf(fB) * fRadius, vCenter.y + sinf(fB) * fRadius), iColor);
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
	// 방은 충돌 검사용 테스트 격자를 빌려 쓴다 (m_tState가 m_tBossState보다 먼저 선언되어 더 오래 산다)
	const std::optional<Shared::CTileGrid>& optGrid = m_tState.Get_Grid();
	m_tBossState.Initialize(optGrid.has_value() ? &*optGrid : nullptr);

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

void CSimulationTool::Update_World(float fTimeDelta)
{
	// 키 입력은 Draw_Windows(ImGui 프레임 안)에서 상태에 넘겨 두고, 여기서는 틱만 진행한다
	m_tState.Advance_Dummy(fTimeDelta);
	m_tBossState.Update_Timeline(fTimeDelta);
	m_tBossState.Update_Room(fTimeDelta);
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
	Handle_DummyKeys();
	Draw_SceneOverlay(tMouse);
	Draw_PanelWindow(tMouse);
	Draw_BossSimWindow(WINDOW_BOSS, m_tBossState);
	Draw_BossTimelineWindow(WINDOW_TIMELINE, m_tBossState);
	Draw_RoomEventWindow(WINDOW_ROOM, m_tBossState);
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

	// DUMMY 모드: 왼쪽 = Dummy를 그 자리로 옮김 (기록 초기화). 오른쪽은 쓰지 않는다
	if (SIMULATION_MODE::DUMMY == m_tState.Get_Mode())
	{
		if (ImGuiMouseButton_Left == m_iDragButton)
			m_tState.Reset_Dummy(tMouse.vWorld);
		return;
	}

	SIMULATION_QUERY_INPUT tInput = m_tState.Get_Input();
	if (ImGuiMouseButton_Left == m_iDragButton)
		tInput.vStart = tMouse.vWorld;
	else
		tInput.vEnd = tMouse.vWorld;
	m_tState.Set_Input(tInput);
}

void CSimulationTool::Handle_DummyKeys()
{
	Shared::VEC2 vDir{};

	// 입력칸에 타이핑 중이거나 Scene에 포커스가 없으면 받지 않는다 (TOOL.md 3·4절)
	const bool bAccept = SIMULATION_MODE::DUMMY == m_tState.Get_Mode()
		&& m_pViewport->Is_Focused() && !ImGui::GetIO().WantTextInput;

	if (bAccept)
	{
		if (ImGui::IsKeyDown(ImGuiKey_A) || ImGui::IsKeyDown(ImGuiKey_LeftArrow))	vDir.fX -= 1.f;
		if (ImGui::IsKeyDown(ImGuiKey_D) || ImGui::IsKeyDown(ImGuiKey_RightArrow))	vDir.fX += 1.f;
		if (ImGui::IsKeyDown(ImGuiKey_W) || ImGui::IsKeyDown(ImGuiKey_UpArrow))		vDir.fY -= 1.f;	// 화면 위 = 안쪽 = -y
		if (ImGui::IsKeyDown(ImGuiKey_S) || ImGui::IsKeyDown(ImGuiKey_DownArrow))	vDir.fY += 1.f;

		// 대각선도 같은 속도가 되도록 길이 1로 맞춘다
		const float fLength = sqrtf(vDir.fX * vDir.fX + vDir.fY * vDir.fY);
		if (fLength > 0.f)
			vDir = Scale(vDir, 1.f / fLength);
	}

	m_tState.Set_DummyMoveDir(vDir);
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
			case SIMULATION_MODE::DUMMY:		Draw_Dummy(pDrawList);		break;
			default:															break;
			}

			Draw_BossRoom(pDrawList);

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

	// 격자 스윕: 검사한 칸 범위(옅게)와 닿은 칸(굵게). 칸 영역은 CTileGrid에 묻는다
	const std::optional<Shared::CTileGrid>& optGrid = m_tState.Get_Grid();
	if (SIMULATION_MODE::SWEEP_GRID == m_tState.Get_Mode() && optGrid.has_value())
	{
		if (tResult.optCheckRange.has_value())
		{
			const ImVec2 vMin = World_To_Screen(optGrid->Get_CellBox(tResult.optCheckRange->tMin).vMin);
			const ImVec2 vMax = World_To_Screen(optGrid->Get_CellBox(tResult.optCheckRange->tMax).vMax);
			pDrawList->AddRectFilled(vMin, vMax, COLOR_CHECK_RANGE);
			pDrawList->AddRect(vMin, vMax, COLOR_CHECK_RANGE_LINE);
		}
		if (tResult.optGridHit.has_value())
		{
			const Shared::AABB2 tCellBox = optGrid->Get_CellBox(tResult.optGridHit->tCoord);
			pDrawList->AddRect(World_To_Screen(tCellBox.vMin), World_To_Screen(tCellBox.vMax), COLOR_HIT, 0.f, 0, 3.f);
		}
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

void CSimulationTool::Draw_Dummy(ImDrawList* pDrawList) const
{
	const SIMULATION_DUMMY& tDummy = m_tState.Get_Dummy();

	// 지나온 경로 (떨림이 있으면 지그재그로 보인다)
	for (size_t i = 1; i < tDummy.vecTrail.size(); ++i)
		pDrawList->AddLine(World_To_Screen(tDummy.vecTrail[i - 1]), World_To_Screen(tDummy.vecTrail[i]), COLOR_TRAIL, 1.5f);

	// 현재 박스와 입력 방향
	pDrawList->AddRect(World_To_Screen(tDummy.tBox.vMin), World_To_Screen(tDummy.tBox.vMax), COLOR_DUMMY, 0.f, 0, 2.f);
	const Shared::VEC2 vCenter = tDummy.tBox.Get_Center();
	if (0.f != tDummy.vMoveDir.fX || 0.f != tDummy.vMoveDir.fY)
		Draw_Arrow(pDrawList, World_To_Screen(vCenter), World_To_Screen(Add(vCenter, Scale(tDummy.vMoveDir, NORMAL_LENGTH))), COLOR_INPUT);

	// 마지막 틱에 부딪힌 벽의 법선.
	// vContacts는 "틱 도중 벽에 닿은 순간"의 중심이라, 닿은 뒤 같은 틱에서 미끄러진 만큼 현재 박스보다 뒤에 있다
	// (벽을 따라 움직이면 매 틱 시작 위치에서 바로 닿으므로 한 틱 전 위치처럼 보인다).
	// 그래서 법선은 현재 박스에서 그 벽을 마주 보는 면의 가운데에서 그리고, 닿은 순간의 중심은 옅은 점으로만 남긴다
	const Shared::MOVE_RESULT& tMove = tDummy.tLastMove;
	const Shared::VEC2 vHalf = tDummy.tBox.Get_Half();
	const int32 iHitCount = std::clamp(tMove.iHitCount, 0, Shared::MAX_SLIDE_ITERATIONS);
	for (int32 i = 0; i < iHitCount; ++i)
	{
		pDrawList->AddCircleFilled(World_To_Screen(tMove.vContacts[i]), 2.5f, COLOR_CONTACT_FAINT);

		const Shared::VEC2& vNormal = tMove.vNormals[i];
		const Shared::VEC2 vFace = Sub(vCenter, Shared::VEC2{ vNormal.fX * vHalf.fX, vNormal.fY * vHalf.fY });
		Draw_Arrow(pDrawList, World_To_Screen(vFace), World_To_Screen(Add(vFace, Scale(vNormal, NORMAL_LENGTH))), COLOR_NORMAL);
	}
}

void CSimulationTool::Draw_BossRoom(ImDrawList* pDrawList) const
{
	if (!m_tBossState.Has_Room())
		return;

	// 참가한 슬롯의 플레이어 바닥 위치 (번호와 함께)
	for (uint8 iSlot = 0; iSlot < Shared::MAX_PLAYERS; ++iSlot)
	{
		if (!m_tBossState.Is_SlotJoined(iSlot))
			continue;
		const ImVec2 vPos = World_To_Screen(m_tBossState.Get_PlayerPos(iSlot));
		pDrawList->AddCircleFilled(vPos, 6.f, COLOR_SLOTS[iSlot]);
		char szSlot[8]{};
		sprintf_s(szSlot, "%u", static_cast<uint32>(iSlot));
		pDrawList->AddText(ImVec2(vPos.x + 8.f, vPos.y - 16.f), COLOR_SLOTS[iSlot], szSlot);
	}

	const Shared::CBoss* pBoss = m_tBossState.Get_Boss();
	if (!pBoss)
		return;

	// 궤적: 걷기는 실선, 순간이동은 점선 화살표 (위치는 툴이 틱마다 기록한 Get_Pos)
	const std::deque<BOSS_TRAIL_POINT>& deqTrail = m_tBossState.Get_BossTrail();
	for (size_t i = 1; i < deqTrail.size(); ++i)
	{
		const ImVec2 vFrom = World_To_Screen(deqTrail[i - 1].vPos);
		const ImVec2 vTo = World_To_Screen(deqTrail[i].vPos);
		if (deqTrail[i].bTeleported)
		{
			Draw_DashedLine(pDrawList, vFrom, vTo, COLOR_BOSS_TELEPORT);
			// 화살촉: 끝에서 10픽셀 앞부터 짧게 Draw_Arrow (점선 위에 촉만 보이게)
			const float fDX = vTo.x - vFrom.x;
			const float fDY = vTo.y - vFrom.y;
			const float fLength = sqrtf(fDX * fDX + fDY * fDY);
			if (fLength > 10.f)
				Draw_Arrow(pDrawList, ImVec2(vTo.x - fDX / fLength * 10.f, vTo.y - fDY / fLength * 10.f), vTo, COLOR_BOSS_TELEPORT);
			pDrawList->AddCircle(vTo, 5.f, COLOR_BOSS_TELEPORT);
		}
		else
			pDrawList->AddLine(vFrom, vTo, COLOR_BOSS_TRAIL, 2.f);
	}

	// 발밑 박스 (중심 = 보스 위치, 크기 = 소환 때 값) + 중심 점 + 접근 거리 원
	const Shared::VEC2 vBossPos = pBoss->Get_Pos();
	const Shared::VEC2 vHalf = Scale(m_tBossState.Get_SpawnedFootSize(), 0.5f);
	const ImVec2 vMin = World_To_Screen(Sub(vBossPos, vHalf));
	const ImVec2 vMax = World_To_Screen(Add(vBossPos, vHalf));
	pDrawList->AddRectFilled(vMin, vMax, COLOR_BOSS_FOOT);
	pDrawList->AddRect(vMin, vMax, COLOR_BOSS, 0.f, 0, 2.f);

	const ImVec2 vCenter = World_To_Screen(vBossPos);
	pDrawList->AddCircleFilled(vCenter, 4.f, COLOR_BOSS);
	// 반지름: 월드 거리만큼 오른쪽 점을 화면으로 옮긴 길이 (월드→화면 배율을 따로 계산하지 않는다)
	const ImVec2 vEdge = World_To_Screen(Shared::VEC2{ vBossPos.fX + m_tBossState.Get_SpawnedApproachDist(), vBossPos.fY });
	const float fRadius = vEdge.x - vCenter.x;
	if (fRadius > 1.f)
		Draw_DashedCircle(pDrawList, vCenter, fRadius, COLOR_APPROACH);
}

void CSimulationTool::Draw_PanelWindow(const SIMULATION_MOUSE& tMouse)
{
	if (ImGui::Begin(WINDOW_PANEL))
	{
		Draw_QueryPanel();
		if (SIMULATION_MODE::DUMMY == m_tState.Get_Mode())
			Draw_DummyPanel();
		else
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
		if (i % 2 == 0 && i + 1 < std::size(MODE_NAMES))	// 두 개씩 한 줄
			ImGui::SameLine();
	}

	ImGui::SeparatorText("입력");

	const SIMULATION_MODE eMode = m_tState.Get_Mode();
	const bool bDummyMode = SIMULATION_MODE::DUMMY == eMode;
	const bool bRayMode = SIMULATION_MODE::RAY_BOX == eMode;
	const bool bHasObstacle = bRayMode || SIMULATION_MODE::SWEEP_BOX == eMode;

	if (bDummyMode)
		ImGui::TextDisabled("Scene: 왼쪽 클릭 = Dummy 놓기, WASD·방향키 = 이동\n(Scene을 클릭해 포커스를 준 뒤)");
	else
		ImGui::TextDisabled("Scene: 왼쪽 클릭·드래그 = 시작, 오른쪽 = 끝");

	// 입력은 복사본을 고친 뒤 상태에 넘긴다 (상태가 질의를 다시 실행한다)
	SIMULATION_QUERY_INPUT tInput = m_tState.Get_Input();
	bool bChanged = false;
	if (!bDummyMode)
	{
		bChanged |= Drag_Vec2(bRayMode ? "시작점" : "박스 중심", tInput.vStart);
		bChanged |= Drag_Vec2(bRayMode ? "끝점" : "목표 중심", tInput.vEnd);
	}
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
		{
			if (tResult.optGridHit.has_value())
				ImGui::Text("닿은 칸 = (%d, %d)", tResult.optGridHit->tCoord.iX, tResult.optGridHit->tCoord.iY);
			if (tResult.optCheckRange.has_value())
			{
				const Shared::CELL_RANGE& tRange = *tResult.optCheckRange;
				ImGui::Text("검사 범위 = (%d, %d) ~ (%d, %d)", tRange.tMin.iX, tRange.tMin.iY, tRange.tMax.iX, tRange.tMax.iY);
			}
		}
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

void CSimulationTool::Draw_DummyPanel()
{
	const SIMULATION_DUMMY& tDummy = m_tState.Get_Dummy();

	ImGui::SeparatorText("Dummy");
	if (!m_tState.Get_Grid().has_value())
	{
		ImGui::PushStyleColor(ImGuiCol_Text, COLOR_ERROR_TEXT);
		ImGui::TextUnformatted("격자가 없어 이동하지 않음");
		ImGui::PopStyleColor();
	}

	float fSpeed = tDummy.fSpeed;
	int32 iTickRate = tDummy.iTickRate;
	bool bChanged = false;
	bChanged |= ImGui::DragFloat("속도 (px/s)", &fSpeed, 1.f, 0.f, 5000.f, "%.0f");
	bChanged |= ImGui::DragInt("틱레이트 (Hz)", &iTickRate, 1.f, 1, 240);
	if (bChanged)
		m_tState.Set_DummySettings(fSpeed, iTickRate);

	if (ImGui::Button("시작 위치로"))
		m_tState.Reset_Dummy(SIMULATION_DUMMY::START_CENTER);

	ImGui::Text("틱 1회 이동량 = %.2f", tDummy.fSpeed / static_cast<float>(tDummy.iTickRate));
	ImGui::Text("처리한 틱 = %llu", static_cast<unsigned long long>(tDummy.iTickCount));

	const Shared::VEC2 vCenter = tDummy.tBox.Get_Center();
	const Shared::VEC2 vSize = Size(tDummy.tBox);
	ImGui::Text("중심 = (%.3f, %.3f)", vCenter.fX, vCenter.fY);
	ImGui::Text("크기 = (%.2f, %.2f)", vSize.fX, vSize.fY);

	ImGui::SeparatorText("마지막 틱");
	ImGui::Text("요청 이동량 = (%.3f, %.3f)", tDummy.vLastDelta.fX, tDummy.vLastDelta.fY);
	ImGui::Text("iHitCount = %d", tDummy.tLastMove.iHitCount);
	const int32 iHitCount = std::clamp(tDummy.tLastMove.iHitCount, 0, Shared::MAX_SLIDE_ITERATIONS);
	for (int32 i = 0; i < iHitCount; ++i)
	{
		ImGui::Text("  [%d] 닿은 순간 중심 (%.3f, %.3f)  법선 (%.0f, %.0f)", i,
					tDummy.tLastMove.vContacts[i].fX, tDummy.tLastMove.vContacts[i].fY,
					tDummy.tLastMove.vNormals[i].fX, tDummy.tLastMove.vNormals[i].fY);
	}
}

void CSimulationTool::Build_DefaultLayout(ImGuiID iDockspaceID)
{
	// 왼쪽 75% Scene(위) + 보스 검사·보스 타임라인·방 이벤트(아래 40%, 탭), 오른쪽 25% 패널
	ImGuiID iRightID = 0;
	ImGuiID iCenterID = 0;
	ImGuiID iBottomID = 0;
	ImGui::DockBuilderSplitNode(iDockspaceID, ImGuiDir_Right, 0.25f, &iRightID, &iCenterID);
	ImGui::DockBuilderSplitNode(iCenterID, ImGuiDir_Down, 0.4f, &iBottomID, &iCenterID);
	ImGui::DockBuilderDockWindow(WINDOW_SCENE, iCenterID);
	ImGui::DockBuilderDockWindow(WINDOW_BOSS, iBottomID);
	ImGui::DockBuilderDockWindow(WINDOW_TIMELINE, iBottomID);
	ImGui::DockBuilderDockWindow(WINDOW_ROOM, iBottomID);
	ImGui::DockBuilderDockWindow(WINDOW_PANEL, iRightID);
}
