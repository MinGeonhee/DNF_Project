#include "pch.h"
#include "CTileGrid.h"

NS_BEGIN(Shared)

std::optional<CTileGrid> CTileGrid::Create(VEC2 vOrigin, float fTileSize, int32_t iWidth, int32_t iHeight, std::vector<uint8_t> vecFlags, std::string* pOutError)
{
	return std::optional<CTileGrid>();
}

CELL_COORD CTileGrid::Get_Cell(VEC2 vPos) const
{
	return CELL_COORD();
}

AABB2 CTileGrid::Get_CellBox(CELL_COORD tCell) const
{
	return AABB2();
}

bool CTileGrid::Is_Blocked(CELL_COORD tCell) const
{
	return false;
}

bool CTileGrid::Is_BlockedAt(VEC2 vPos) const
{
	return false;
}

NS_END