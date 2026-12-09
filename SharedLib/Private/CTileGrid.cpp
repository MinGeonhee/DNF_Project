#include "pch.h"
#include "CTileGrid.h"

NS_BEGIN(Shared)

// 크기·플래그를 검사해 격자를 만든다. 실패하면 nullopt, pOutError에 사람이 읽을 이유를 넣는다.
// 실패 조건: fTileSize <= 0, iWidth/iHeight <= 0, vecFlags.size() != iWidth * iHeight
std::optional<CTileGrid> CTileGrid::Create(VEC2 vOrigin, float fTileSize, int32_t iWidth, int32_t iHeight, std::vector<uint8_t> vecFlags, std::string* pOutError)
{
	if (pOutError == nullptr)
		return std::nullopt;


	if ( !(fTileSize > 0) || iWidth <= 0 || iHeight <= 0)
	{
		*pOutError = { "CTileGrid::Create, Failed! under zero" };
		return std::nullopt;
	}
	if (vecFlags.size() != (size_t)iWidth * (size_t)iHeight)
	{
		*pOutError = { "CTileGrid::Create, Failed! container size was not matched" };
		return std::nullopt;
	}


	CTileGrid grid;
	grid.m_fTileSize = fTileSize;
	grid.m_iHeight = iHeight;
	grid.m_iWidth = iWidth;
	grid.m_vOrigin = vOrigin;
	grid.m_vecFlags = std::move(vecFlags);
	return std::make_optional<CTileGrid>(std::move(grid));
}

NS_END