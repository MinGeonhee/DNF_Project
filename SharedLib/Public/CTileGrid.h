#pragma once

// [SharedLib] 엔진을 모른다. 표준 라이브러리만 쓴다.
// 맵의 이동 가능 여부를 담는 타일 격자. 칸 하나 = 1바이트 플래그.
//
//  - 0번 칸 = 왼쪽 안쪽 모서리 (화면 왼쪽 위). 칸 번호는 +x(오른쪽), +y(앞쪽, 화면 아래)로 증가한다
//  - 일렬 인덱스 = y * Get_Width() + x  → 맵 파일의 첫 줄이 화면 맨 위 줄과 같다
//  - 칸은 정사각형. 한 변은 플레이어 발밑 박스의 d 기준 (임시 25)
#include <cstdint>
#include <optional>
#include <cmath>
#include <string>
#include <vector>
#include <array>
#include "SharedMath.h"

NS_BEGIN(Shared)
struct CELL_COORD
{
	int32_t		iX{ 0 };
	int32_t		iY{ 0 };
};

class CTileGrid final
{
public:
	// 칸 플래그 비트
	static constexpr uint8_t	TILE_WALKABLE = 1u << 0;

public:
	// 크기·플래그를 검사해 격자를 만든다. 실패하면 nullopt, pOutError에 사람이 읽을 이유를 넣는다.
	// 실패 조건: fTileSize <= 0, iWidth/iHeight <= 0, vecFlags.size() != iWidth * iHeight
	static std::optional<CTileGrid>	Create(VEC2 vOrigin, float fTileSize,
										   int32_t iWidth, int32_t iHeight,
										   std::vector<uint8_t> vecFlags,
										   std::string* pOutError = nullptr);

public:
	// 위치가 속한 칸. 버림이 아니라 내림이다 (원점보다 왼쪽·안쪽이면 음수 칸)
	CELL_COORD		Get_Cell(VEC2 vPos) const {
		return CELL_COORD((int)std::floor((vPos.fX - m_vOrigin.fX) / m_fTileSize),
						  (int)std::floor((vPos.fY - m_vOrigin.fY) / m_fTileSize));
	}

	// 격자 밖의 칸은 막힌 것으로 답한다 (방 테두리에 벽 칸을 따로 칠하지 않아도 된다)
	bool			Is_Blocked(CELL_COORD tCell) const {
		return tCell.iX < 0 || tCell.iX >= m_iWidth || tCell.iY < 0 || tCell.iY >= m_iHeight
					|| !(m_vecFlags[tCell.iY * m_iWidth + tCell.iX] & TILE_WALKABLE);
	}
	
	bool			Is_BlockedAt(VEC2 vPos) const {
		return Is_Blocked(Get_Cell(vPos));
	}

	// 칸이 차지하는 바닥 영역
	AABB2			Get_CellBox(CELL_COORD tCell) const	{
		VEC2 min{ m_vOrigin.fX + tCell.iX * m_fTileSize, m_vOrigin.fY + tCell.iY * m_fTileSize };
		return AABB2(min, VEC2{ min.fX + m_fTileSize, min.fY + m_fTileSize });
	}

	int32_t			Get_Width() const		{ return m_iWidth; }
	int32_t			Get_Height() const		{ return m_iHeight; }
	float			Get_TileSize() const	{ return m_fTileSize; }
	VEC2			Get_Origin() const		{ return m_vOrigin; }

private:
	CTileGrid() = default;

private:
	VEC2					m_vOrigin;
	float					m_fTileSize{ 0.f };
	int32_t					m_iWidth{ 0 };
	int32_t					m_iHeight{ 0 };
	std::vector<uint8_t>	m_vecFlags;
};
NS_END
