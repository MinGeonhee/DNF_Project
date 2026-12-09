#include "pch.h"
#include "Collision.h"

NS_BEGIN(Shared)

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