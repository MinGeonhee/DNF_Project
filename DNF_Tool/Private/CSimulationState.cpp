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
}
