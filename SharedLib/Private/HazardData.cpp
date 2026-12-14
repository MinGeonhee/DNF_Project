#include "pch.h"
#include "HazardData.h"

NS_BEGIN(Shared)

HAZARD_PHASE Get_HazardPhase(const COMPILED_HAZARD& tHazrd, uint32_t iElapsedTicks)
{
	if (iElapsedTicks < tHazrd.iWarnTicks)
		return HAZARD_PHASE::Warning;
	
	if(iElapsedTicks < (tHazrd.iWarnTicks + tHazrd.iActiveTicks))
		return HAZARD_PHASE::Active;

	return HAZARD_PHASE::Finished;
}

bool Is_HitTick(const COMPILED_HAZARD& tHazard, uint32_t iElapsedTicks)
{
	if (Get_HazardPhase(tHazard, iElapsedTicks) != HAZARD_PHASE::Active)
		return false;

	uint32_t iAfter = iElapsedTicks - tHazard.iWarnTicks;
	if (tHazard.iRehitTicks == 0)
		return iAfter == 0;

	return (iAfter % tHazard.iRehitTicks) == 0;
}

bool Is_HitByHazard(const COMPILED_HAZARD& tHazard, const HAZARD_GEOMETRY& tGeometry, uint32_t iElapsedTicks, const HAZARD_TARGET& tTarget)
{
	if (Is_HitTick(tHazard, iElapsedTicks) == false)
		return false;

	if (tTarget.fHeight > tHazard.tData.fHitHeight)
		return false;

	return Is_OverlapHazard(tGeometry, tTarget.vFloorPos, tTarget.fRadius);
}

NS_END
