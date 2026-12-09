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

	// 한 칸 폭 틈: 열 32~35를 전부 막고 행 6만 비운다 (x 방향 통로, 높이 25)
	Block_Cells(vecFlags, 32, 0, 4, 6);
	Block_Cells(vecFlags, 32, 7, 4, TEST_GRID_HEIGHT - 7);

	m_strGridError.clear();
	m_optGrid = Shared::CTileGrid::Create(Shared::VEC2{ 0.f, 0.f }, TEST_TILE_SIZE, TEST_GRID_WIDTH, TEST_GRID_HEIGHT,
										  std::move(vecFlags), &m_strGridError);

	Run_Query();	// 격자가 바뀌었으니 격자를 쓰는 모드의 결과도 다시 구한다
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
	m_tInput = tInput;
	Run_Query();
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
			m_tResult.optHit = Shared::Sweep_Grid(tMover, vDelta, *m_optGrid);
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
