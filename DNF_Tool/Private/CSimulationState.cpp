#include "pch.h"
#include "CSimulationState.h"

USING(Tool)

namespace
{
	// [임시] 테스트 격자: 40×12칸, 칸 한 변 25 (= 발밑 박스 d), 원점 (0, 0)
	constexpr float		TEST_TILE_SIZE		= 25.f;
	constexpr int32		TEST_GRID_WIDTH		= 40;
	constexpr int32		TEST_GRID_HEIGHT	= 12;

	// 칸 (iX, iY)~(iX + iCountX - 1, iY + iCountY - 1)을 막는다 (격자 밖은 무시)
	void Block_Cells(std::vector<uint8_t>& vecFlags, int32 iX, int32 iY, int32 iCountX, int32 iCountY)
	{
		for (int32 y = iY; y < iY + iCountY; ++y)
		{
			for (int32 x = iX; x < iX + iCountX; ++x)
			{
				if (x < 0 || x >= TEST_GRID_WIDTH || y < 0 || y >= TEST_GRID_HEIGHT)
					continue;
				vecFlags[static_cast<size_t>(y) * TEST_GRID_WIDTH + x] = 0;
			}
		}
	}
}

void CSimulationState::Build_TestGrid()
{
	// 전부 이동 가능으로 시작해 지형만 막는다
	std::vector<uint8_t> vecFlags(static_cast<size_t>(TEST_GRID_WIDTH) * TEST_GRID_HEIGHT, Shared::CTileGrid::TILE_WALKABLE);

	// 2×2 기둥 (모서리 충돌)
	Block_Cells(vecFlags, 8, 4, 2, 2);

	// ㄱ자 벽: 가로 (열 18~26, 행 2) + 세로 (열 26, 행 2~8). 안쪽 모서리는 칸 (25, 3) 쪽 (두 벽에 연속으로 부딪힘)
	Block_Cells(vecFlags, 18, 2, 9, 1);
	Block_Cells(vecFlags, 26, 2, 1, 7);

	// 틈 (x 방향 통로): 열 32~35를 막고 두 군데를 비운다.
	// 규칙: 지나가야 하는 틈은 발밑 d의 1.5~2배 이상. 크기가 같은 틈(d = 칸 한 변)은 지나가지 않는 것이 정상이다
	//  - 행 2: 한 칸 틈 (높이 25 = d) → 기획상 만들지 않는 경우. 경계 위는 "밖"이라 높이가 정확히 맞으면 지나가고,
	//          조금이라도 어긋나면 막힌다 (결과가 정렬에 따라 갈리는 것을 확인하는 용도)
	//  - 행 7~8: 두 칸 틈 (높이 50 = 2d) → 지나가야 한다
	Block_Cells(vecFlags, 32, 0, 4, 2);
	Block_Cells(vecFlags, 32, 3, 4, 4);
	Block_Cells(vecFlags, 32, 9, 4, TEST_GRID_HEIGHT - 9);

	m_strGridError.clear();
	m_optGrid = Shared::CTileGrid::Create(Shared::VEC2{ 0.f, 0.f }, TEST_TILE_SIZE, TEST_GRID_WIDTH, TEST_GRID_HEIGHT,
										  std::move(vecFlags), &m_strGridError);

	Run_Query();	// 격자가 바뀌었으니 격자를 쓰는 모드의 결과도 다시 구한다
	Reset_Dummy(SIMULATION_DUMMY::START_CENTER);
}

void CSimulationState::Reset_Dummy(const Shared::VEC2& vCenter)
{
	m_tDummy.tBox = Make_Box(vCenter, m_tInput.vMoverSize);
	m_tDummy.fTickAccumulator = 0.f;
	m_tDummy.iTickCount = 0;
	m_tDummy.vLastDelta = Shared::VEC2{};
	m_tDummy.tLastMove = Shared::MOVE_RESULT{};
	m_tDummy.tLastMove.tBox = m_tDummy.tBox;
	m_tDummy.vecTrail.clear();
	m_tDummy.vecTrail.push_back(vCenter);
}

void CSimulationState::Set_DummyMoveDir(const Shared::VEC2& vDir)
{
	m_tDummy.vMoveDir = vDir;
}

void CSimulationState::Set_DummySettings(float fSpeed, int32 iTickRate)
{
	m_tDummy.fSpeed = (std::max)(fSpeed, 0.f);
	m_tDummy.iTickRate = std::clamp(iTickRate, 1, 240);
}

void CSimulationState::Advance_Dummy(float fTimeDelta)
{
	if (SIMULATION_MODE::DUMMY != m_eMode || !m_optGrid.has_value())
	{
		m_tDummy.fTickAccumulator = 0.f;
		return;
	}

	// 고정 틱: 서버처럼 프레임 시간과 무관하게 같은 이동량으로 진행한다.
	// 프레임이 크게 밀리면(디버거 정지 등) 틱을 몰아서 처리하지 않고 버린다
	constexpr int32 MAX_TICKS_PER_UPDATE = 5;
	const float fTickTime = 1.f / static_cast<float>(m_tDummy.iTickRate);
	m_tDummy.fTickAccumulator += fTimeDelta;

	int32 iTicks = 0;
	while (m_tDummy.fTickAccumulator >= fTickTime && iTicks < MAX_TICKS_PER_UPDATE)
	{
		m_tDummy.fTickAccumulator -= fTickTime;
		Step_DummyTick();
		++iTicks;
	}
	if (iTicks == MAX_TICKS_PER_UPDATE)
		m_tDummy.fTickAccumulator = 0.f;
}

void CSimulationState::Step_DummyTick()
{
	// 입력이 없으면 SharedLib를 부르지 않는다 (마지막 결과를 남겨 둔다)
	if (0.f == m_tDummy.vMoveDir.fX && 0.f == m_tDummy.vMoveDir.fY)
		return;

	const float fStep = m_tDummy.fSpeed / static_cast<float>(m_tDummy.iTickRate);
	m_tDummy.vLastDelta = Shared::VEC2{ m_tDummy.vMoveDir.fX * fStep, m_tDummy.vMoveDir.fY * fStep };
	m_tDummy.tLastMove = Shared::Move_WithSlide(m_tDummy.tBox, m_tDummy.vLastDelta, *m_optGrid);
	m_tDummy.tBox = m_tDummy.tLastMove.tBox;
	++m_tDummy.iTickCount;

	const Shared::VEC2 vCenter = m_tDummy.tBox.Get_Center();
	if (m_tDummy.vecTrail.empty()
		|| m_tDummy.vecTrail.back().fX != vCenter.fX || m_tDummy.vecTrail.back().fY != vCenter.fY)
	{
		if (m_tDummy.vecTrail.size() >= SIMULATION_DUMMY::TRAIL_MAX)
			m_tDummy.vecTrail.erase(m_tDummy.vecTrail.begin());
		m_tDummy.vecTrail.push_back(vCenter);
	}
}

void CSimulationState::Set_Mode(SIMULATION_MODE eMode)
{
	if (eMode == m_eMode)
		return;

	m_eMode = eMode;
	Run_Query();
}

void CSimulationState::Set_Input(const SIMULATION_QUERY_INPUT& tInput)
{
	// 박스 크기는 Dummy도 함께 쓴다. 크기가 바뀌면 Dummy를 중심 기준으로 다시 만든다
	const bool bSizeChanged = tInput.vMoverSize.fX != m_tInput.vMoverSize.fX || tInput.vMoverSize.fY != m_tInput.vMoverSize.fY;

	m_tInput = tInput;
	Run_Query();

	if (bSizeChanged)
		m_tDummy.tBox = Make_Box(m_tDummy.tBox.Get_Center(), m_tInput.vMoverSize);
}

void CSimulationState::Run_Query()
{
	m_tResult = SIMULATION_QUERY_RESULT{};

	const Shared::VEC2 vDelta{ m_tInput.vEnd.fX - m_tInput.vStart.fX, m_tInput.vEnd.fY - m_tInput.vStart.fY };
	const Shared::AABB2 tMover = Make_Box(m_tInput.vStart, m_tInput.vMoverSize);
	const Shared::AABB2 tObstacle = Make_Box(m_tInput.vObstacleCenter, m_tInput.vObstacleSize);

	switch (m_eMode)
	{
	case SIMULATION_MODE::RAY_BOX:
		m_tResult.optHit = Shared::Raycast_Box(m_tInput.vStart, vDelta, tObstacle);
		m_tResult.bRan = true;
		break;

	case SIMULATION_MODE::SWEEP_BOX:
		m_tResult.optHit = Shared::Sweep_Box(tMover, vDelta, tObstacle);
		m_tResult.bRan = true;
		break;

	case SIMULATION_MODE::SWEEP_GRID:
		if (m_optGrid.has_value())
		{
			// 검사 범위는 Sweep_Grid 안과 같은 함수로 구한다 (툴이 범위 계산을 따로 갖지 않는다)
			m_tResult.optCheckRange = m_optGrid->Get_CellRange(Shared::Get_SweepBounds(tMover, vDelta));
			m_tResult.optGridHit = Shared::Sweep_Grid(tMover, vDelta, *m_optGrid);
			if (m_tResult.optGridHit.has_value())
				m_tResult.optHit = m_tResult.optGridHit->tHit;
			m_tResult.bRan = true;
		}
		break;

	case SIMULATION_MODE::MOVE_SLIDE:
		if (m_optGrid.has_value())
		{
			m_tResult.tMove = Shared::Move_WithSlide(tMover, vDelta, *m_optGrid);
			m_tResult.bRan = true;
		}
		break;

	default:
		break;
	}
}
