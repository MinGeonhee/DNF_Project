#include "pch.h"
#include "CBossMover.h"

NS_BEGIN(Shared)

void CBossMover::Step(VEC2& vPos, VEC2 vFootSize, float fTickSec, const BOSS_STEP_INPUT& tInput)
{
	if (m_tOrder.iEndTick != 0 && tInput.iTick >= m_tOrder.iEndTick)
		Stop();

	VEC2 vTarget{};
	switch (m_tOrder.eGoal)
	{
	case MOVE_GOAL::None:
		return;

	case MOVE_GOAL::ChaseNearest:
	{
		std::optional<NEAREST_PLAYER> tNearest = Find_NearestPlayer(tInput, vPos);
		if (tNearest == std::nullopt)
			return;

		vTarget = tNearest->vPos;
	} break;
	case MOVE_GOAL::MoveTo:
	{
		vTarget = m_tOrder.vTarget;
	} break;
	}

	const VEC2 vDiff = vTarget - vPos;
	const float fDist = std::sqrt(vDiff.Dot(vDiff));

	if (fDist <= m_tOrder.fStopDist)
	{
		if (m_tOrder.eGoal == MOVE_GOAL::MoveTo)
			Stop();

		return;
	}

	const float fStep = (std::min)(m_tOrder.fSpeed * fTickSec, fDist - m_tOrder.fStopDist);
	const VEC2 vDelta = vDiff * (fStep / fDist);
	if (m_tOrder.isIgnoreGrid)
	{
		vPos += vDelta;
		return;
	}

	const VEC2 vHalf = vFootSize * 0.5f;
	const AABB2 tBox{ vPos - vHalf, vPos + vHalf };
	assert(tInput.pGrid && "CBossMover::Step, grid was nullptr");
	const MOVE_RESULT tResult = Move_WithSlide(tBox, vDelta, *tInput.pGrid);

	vPos = tResult.tBox.Get_Center();
}

NS_END