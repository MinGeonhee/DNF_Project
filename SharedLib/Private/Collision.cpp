#include "pch.h"
#include "Collision.h"

NS_BEGIN(Shared)

std::optional<SLAB_INTERVAL> Compute_SlabInterval(float fOrigin, float fDelta, float fSlabMin, float fSlabMax)
{
	if (std::abs(fDelta) < PARALLEL_EPSILON)
	{
		// 경계 위도 밖으로 본다: 벽과 나란히 닿아 움직이는 것은 충돌이 아니다 (헤더 주석 참고)
		if (fOrigin <= fSlabMin || fOrigin >= fSlabMax)
			return std::nullopt;

		constexpr float fInf = std::numeric_limits<float>::infinity();
		return SLAB_INTERVAL{ -fInf , fInf };
	}

	// 시작 + t × 이동량 = 경계  →  t = (경계 - 시작) / 이동량
	const float fT1 = (fSlabMin - fOrigin) / fDelta;
	const float fT2 = (fSlabMax - fOrigin) / fDelta;
	// 방향과 상관없이 작은 쪽이 진입, 큰 쪽이 이탈 (방향 분기가 필요 없다)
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

	// 두 띠에 동시에 있는 구간: 진입은 늦게 들어가는 쪽, 이탈은 먼저 나가는 쪽
	const float fEnter = (std::max)(slabX->fEnter, slabY->fEnter);
	const float fExit = (std::min)(slabX->fExit, slabY->fExit);

	// 겹침 없음
	if (fEnter > fExit)
		return std::nullopt;

	// 박스 안에서 출발 (또는 박스가 뒤에 있음). 둘 다 이번 이동을 막지 않는다
	if (fEnter < 0)
		return std::nullopt;

	// 이번 틱에 안 닿음
	if (fEnter > 1)
		return std::nullopt;

	// 법선: 진입 t를 결정한(마지막에 들어간) 축의 면. 동률이면 x.
	// 부호는 그 축 이동 방향의 반대 (면이 레이를 마주 본다)
	VEC2 vNormal{0, 0};
	if (slabX->fEnter >= slabY->fEnter)
		vNormal.fX = vDelta.fX > 0.f ? -1.f : 1.f;
	else
		vNormal.fY = vDelta.fY > 0.f ? -1.f : 1.f;

	return RAY_HIT{ fEnter, vNormal };
}

std::optional<RAY_HIT> Sweep_Box(const AABB2& tMover, VEC2 vDelta, const AABB2& tObstacle)
{
	// 민코프스키 합: 내 박스를 중심점으로 줄이고, 그만큼 장애물을 사방으로 반 크기씩 부풀린다.
	// 중심이 부풀린 장애물에 닿는 순간 = 내 박스가 원래 장애물에 닿는 순간. t와 법선이 그대로 같다
	VEC2 vMoverHalf{ tMover.Get_Half() };
	VEC2 vMoverOrigin{ tMover.Get_Center() };
	
	const AABB2 tBigger{ tObstacle.vMin - vMoverHalf, tObstacle.vMax + vMoverHalf };
	return Raycast_Box(vMoverOrigin, vDelta, tBigger);
}

// ---------------------------------------------------------------------
// 4단계: 격자 스윕 (약속은 헤더 주석 참고)
// ---------------------------------------------------------------------
std::optional<GRID_HIT> Sweep_Grid(const AABB2& tMover, VEC2 vDelta, const CTileGrid& Grid)
{
	// 범위를 격자 안으로 자르지 않는다: 격자 밖 칸도 검사해야 테두리가 벽이 된다
	CELL_RANGE tRange = Grid.Get_CellRange(Get_SweepBounds(tMover, vDelta));
	std::optional<GRID_HIT> best{};
	for (int y = tRange.tMin.iY; y <= tRange.tMax.iY; ++y)
	{
		for (int x = tRange.tMin.iX; x <= tRange.tMax.iX; ++x)
		{
			std::optional<RAY_HIT> result{};
			CELL_COORD tEntry{x, y};

			// 벽에 안막혔으면 건너 뛰기
			if (Grid.Is_Blocked(tEntry) == false)
				continue;

			result = Sweep_Box(tMover, vDelta, Grid.Get_CellBox(tEntry));
			if (!result)
				continue;
			// 더 작을 때만 바꾼다: 같은 t면 먼저 찾은 칸 유지
			if (!best || result.value().fT < best.value().tHit.fT)
			{
				best = GRID_HIT{ tEntry, *result };
			}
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

		std::optional<GRID_HIT> result = Sweep_Grid(tGo, vRemain, Grid);
		if (result == std::nullopt)
		{
			tGo = tGo.Get_Moved(vRemain);
			break;
		}
		const RAY_HIT& tHit = result.value().tHit;


		// 접촉 위치까지 이동 + 법선 방향으로 SKIN_WIDTH만큼 띄운다
		tGo = tGo.Get_Moved((vRemain* tHit.fT) + (tHit.vNormal * SKIN_WIDTH));
		moveResult.vNormals[moveResult.iHitCount] = tHit.vNormal;
		moveResult.vContacts[moveResult.iHitCount++] = tGo.Get_Center();
		// 못 간 양만 남기고, 벽을 파고드는 성분(법선 성분)을 빼서 벽과 나란한 성분만 남긴다
		vRemain *= (1.f - tHit.fT);
		vRemain -= (vRemain.Dot(tHit.vNormal) * tHit.vNormal);
	}

	// 결과 위치는 여기서 한 번만 기록한다 (어느 길로 반복문을 나가도 빠지지 않도록)
	moveResult.tBox = tGo;
	return moveResult;
}

bool Is_BoxBlocked(const AABB2& tBox, const CTileGrid& Grid)
{
	CELL_RANGE tRange = Grid.Get_CellRange(tBox);
	for (int32_t y = tRange.tMin.iY; y <= tRange.tMax.iY; ++y)
	{
		for (int32_t x = tRange.tMin.iX; x <= tRange.tMax.iX; ++x)
		{
			if (Grid.Is_Blocked({ x, y }))
				return true;
		}
	}
	return false;
}

NS_END