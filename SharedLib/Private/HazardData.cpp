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

std::optional<HAZARD_GEOMETRY> Build_HazardGeometry(const HAZARD_PRESET& tPreset, VEC2 vPos, VEC2 vTarget)
{
	HAZARD_GEOMETRY result{};
	switch (tPreset.eKind)
	{
		case HAZARD_KIND::Circle:
		{
			result.eShape = HAZARD_SHAPE::Circle;
			result.vCenter = vPos;
			result.fRadius = tPreset.fRadius;
			return result;
		}
		case HAZARD_KIND::Ring:
		{
			result.eShape = HAZARD_SHAPE::Ring;
			result.vCenter = vPos;
			result.fRadius = tPreset.fRadius;
			result.fInnerRadius = tPreset.fInnerRadius;
			return result;
		}
		case HAZARD_KIND::Box:
		{
			result.eShape = HAZARD_SHAPE::Rect;
			result.vCenter = vPos;
			result.vHalfSize = tPreset.vHalfSize;
			return result;
		}
		case HAZARD_KIND::Line:
		{
			const VEC2 vDiff = To_FloorSpace(vTarget - vPos);
			if (vDiff.Dot(vDiff) == 0.f)
				return std::nullopt;
			return Make_LineRect(vPos, vTarget, tPreset.fHalfAngleDeg);
		}
		case HAZARD_KIND::Sector:
			return Make_Sector(vPos, vTarget, tPreset.fRadius, tPreset.fHalfAngleDeg);
	}
	assert(false);
	return std::nullopt;
}

NS_END
