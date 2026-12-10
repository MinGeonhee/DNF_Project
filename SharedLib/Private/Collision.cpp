#include "pch.h"
#include "CTileGrid.h"
#include "Collision.h"

NS_BEGIN(Shared)

// fOrigin + t * fDelta 가 [fSlabMin, fSlabMax] 안에 있는 t 구간을 돌려준다.
//  - |fDelta| < PARALLEL_EPSILON 이면 나누지 않는다.
//      fOrigin이 범위 밖이면 nullopt, 범위 안이면 (-inf, +inf)
//  - 그 외에는 두 경계로 구한 t 중 작은 쪽이 fEnter, 큰 쪽이 fExit
//  - t를 [0, 1]로 자르지 않는다. 자르는 것은 호출하는 쪽의 몫이다
std::optional<SLAB_INTERVAL> Compute_SlabInterval(float fOrigin, float fDelta, float fSlabMin, float fSlabMax)
{
	if (std::abs(fDelta) < PARALLEL_EPSILON)
	{
		if (fOrigin < fSlabMin || fOrigin > fSlabMax)
			return std::nullopt;

		constexpr float fInf = std::numeric_limits<float>::infinity();
		return SLAB_INTERVAL{ -fInf , fInf };
	}

	const float fT1 = (fSlabMin - fOrigin) / fDelta;
	const float fT2 = (fSlabMax - fOrigin) / fDelta;
	return SLAB_INTERVAL{ (std::min)(fT1, fT2), (std::max)(fT1, fT2)};
}

std::optional<RAY_HIT> Raycast_Box(VEC2 vOrigin, VEC2 vDelta, const AABB2& tBox)
{
	std::optional<SLAB_INTERVAL> slabX{ Compute_SlabInterval(vOrigin.fX, vDelta.fX, tBox.vMin.fX, tBox.vMax.fX) };
	if (!slabX)
		return std::nullopt;
	std::optional<SLAB_INTERVAL> slabY{ Compute_SlabInterval(vOrigin.fY, vDelta.fY, tBox.vMin.fY, tBox.vMax.fY) };
	if (!slabY)
		return std::nullopt;

	const float fEnter = (std::max)(slabX->fEnter, slabY->fEnter);
	const float fExit = (std::min)(slabX->fExit, slabY->fExit);

	// 겹침 없음
	if (fEnter > fExit)
		return std::nullopt;

	// 박스 안에서 출발
	if (fEnter < 0)
		return std::nullopt;

	// 이번 틱에 안 닿음
	if (fEnter > 1)
		return std::nullopt;

	// 법선은 델타 방향의 반대방향
	VEC2 vNormal{0, 0};
	if (slabX->fEnter >= slabY->fEnter)
		vNormal.fX = vDelta.fX > 0.f ? -1.f : 1.f;
	else
		vNormal.fY = vDelta.fY > 0.f ? -1.f : 1.f;

	return RAY_HIT{ fEnter, vNormal };
}

std::optional<RAY_HIT> Sweep_Box(const AABB2& tMover, VEC2 vDelta, const AABB2& tObstacle)
{
	VEC2 vMoverHalf{ tMover.Get_Half() };
	VEC2 vMoverOrigin{ tMover.Get_Center() };
	
	const AABB2 tBigger{ tObstacle.vMin - vMoverHalf, tObstacle.vMax + vMoverHalf };
	return Raycast_Box(vMoverOrigin, vDelta, tBigger);
}

// ---------------------------------------------------------------------
// 4단계: 격자 스윕
// ---------------------------------------------------------------------

// tMover가 vDelta만큼 이동할 때 격자의 막힌 칸 중 가장 먼저 닿는 지점을 돌려준다.
//  - 검사 대상은 이동 전과 이동 후의 tMover를 모두 덮는 범위 안의 막힌 칸뿐이다
//  - 반환값의 의미는 Raycast_Box와 같다
std::optional<RAY_HIT> Sweep_Grid(const AABB2& tMover, VEC2 vDelta, const CTileGrid& Grid)
{
	AABB2 tMoved = tMover.Get_Moved(vDelta);
	VEC2 vMin = {(std::min)(tMoved.vMin.fX, tMover.vMin.fX), (std::min)(tMoved.vMin.fY, tMover.vMin.fY)};
	VEC2 vMax = { (std::max)(tMoved.vMax.fX, tMover.vMax.fX), (std::max)(tMoved.vMax.fY, tMover.vMax.fY) };
	CELL_COORD tMin = Grid.Get_Cell(vMin);
	CELL_COORD tMax = Grid.Get_Cell(vMax);
	std::optional<RAY_HIT> best{};
	for (int y = tMin.iY; y <= tMax.iY; ++y)
	{
		for (int x = tMin.iX; x <= tMax.iX; ++x)
		{
			std::optional<RAY_HIT> result{};
			CELL_COORD tEntry{x, y};

			// 벽에 안막혔으면 건너 뛰기
			if (Grid.Is_Blocked(tEntry) == false)
				continue;

			result = Sweep_Box(tMover, vDelta, Grid.Get_CellBox(tEntry));
			if (!result)
				continue;
			if (!best || result.value().fT < best.value().fT)
				best = result;
		}
	}

	return best;
}

MOVE_RESULT Move_WithSlide(const AABB2& tMover, VEC2 vDelta, const CTileGrid& Grid)
{
	MOVE_RESULT moveResult{};
	AABB2 tGo(tMover);
	VEC2 vRemain{ vDelta };
	for (int i = 0; i < MAX_SLIDE_ITERATIONS; ++i)
	{
		if (vRemain.Dot(vRemain) < MIN_MOVE_LENGTH_SQ)
			break;

		std::optional<RAY_HIT> result = Sweep_Grid(tGo, vRemain, Grid);
		if (result == std::nullopt)
		{
			tGo = tGo.Get_Moved(vRemain);
			break;
		}
		const RAY_HIT& tHit = *result;


		tGo = tGo.Get_Moved((vRemain* tHit.fT) + (tHit.vNormal * SKIN_WIDTH));
		moveResult.tBox = tGo;
		moveResult.vNormals[moveResult.iHitCount] = tHit.vNormal;
		moveResult.vContacts[moveResult.iHitCount++] = tGo.Get_Center();
		vRemain *= (1.f - tHit.fT);
		vRemain -= (vRemain.Dot(tHit.vNormal) * tHit.vNormal);
	}

	moveResult.tBox = tGo;
	return moveResult;
}

NS_END