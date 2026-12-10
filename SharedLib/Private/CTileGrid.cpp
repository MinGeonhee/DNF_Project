#include "pch.h"
#include "CTileGrid.h"

NS_BEGIN(Shared)

// 약속은 헤더 주석 참고.
// !(fTileSize > 0)으로 쓴 이유: fTileSize <= 0은 NaN을 통과시킨다 (NaN 비교는 항상 거짓)
std::optional<CTileGrid> CTileGrid::Create(VEC2 vOrigin, float fTileSize, int32_t iWidth, int32_t iHeight, std::vector<uint8_t> vecFlags, std::string* pOutError)
{
	if ( !(fTileSize > 0) || iWidth <= 0 || iHeight <= 0)
	{
		if (pOutError)
			*pOutError = { "CTileGrid::Create, Failed! under zero" };
		return std::nullopt;
	}
	// 양수 확인 뒤 size_t로 곱한다: int32 곱셈은 넘칠 수 있다
	if (vecFlags.size() != (size_t)iWidth * (size_t)iHeight)
	{
		if (pOutError)
			*pOutError = { "CTileGrid::Create, Failed! container size was not matched" };
		return std::nullopt;
	}


	// 생성자가 private이라 클래스 안(Create)에서 만들고, 완성된 객체를 이동해서 optional에 담는다.
	// vecFlags는 값으로 받아 이동하므로 플래그 벡터가 한 번도 복사되지 않는다
	CTileGrid grid;
	grid.m_fTileSize = fTileSize;
	grid.m_iHeight = iHeight;
	grid.m_iWidth = iWidth;
	grid.m_vOrigin = vOrigin;
	grid.m_vecFlags = std::move(vecFlags);
	return std::make_optional<CTileGrid>(std::move(grid));
}

NS_END