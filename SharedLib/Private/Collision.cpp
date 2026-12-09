#include "pch.h"
#include "Collision.h"

NS_BEGIN(Shared)

// fOrigin + t * fDelta 가 [fSlabMin, fSlabMax] 안에 있는 t 구간을 돌려준다.
//  - |fDelta| < PARALLEL_EPSILON 이면 나누지 않는다.
//      fOrigin이 범위 밖이면 nullopt, 범위 안이면 (-inf, +inf)
//  - 그 외에는 두 경계로 구한 t 중 작은 쪽이 fEnter, 큰 쪽이 fExit
//  - t를 [0, 1]로 자르지 않는다. 자르는 것은 호출하는 쪽의 몫이다
std::optional<SLAB_INTERVAL> Compute_SlabInterval(float fOrigin, float fDelta, float fSlabMin, float fSlabMax)
{
	return std::optional<SLAB_INTERVAL>();
}

std::optional<RAY_HIT> Raycast_Box(VEC2 vOrigin, VEC2 vDelta, const AABB2& tBox)
{
	return std::optional<RAY_HIT>();
}

std::optional<RAY_HIT> Sweep_Box(const AABB2& tMover, VEC2 vDelta, const AABB2& tObstacle)
{
	return std::optional<RAY_HIT>();
}

std::optional<RAY_HIT> Sweep_Grid(const AABB2& tMover, VEC2 vDelta, const CTileGrid& Grid)
{
	return std::optional<RAY_HIT>();
}

MOVE_RESULT Move_WithSlide(const AABB2& tMover, VEC2 vDelta, const CTileGrid& Grid)
{
	return MOVE_RESULT();
}

NS_END