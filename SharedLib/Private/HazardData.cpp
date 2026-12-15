#include "pch.h"
#include "HazardData.h"

NS_BEGIN(Shared)

namespace
{
	// 길이 0이면 오른쪽 (Make_Sector와 같은 규칙)
	VEC2 Normalize_OrRight(VEC2 v)
	{
		const float fLength = std::sqrt(v.Dot(v));
		return fLength > 0.f ? v / fLength : VEC2{ 1.f, 0.f };
	}
}

VEC2 Update_TrackedCenter(const COMPILED_HAZARD& tHazard, HAZARD_TRACK_STATE& tState, uint32_t iElapsedTicks, VEC2 vTargetFloorPos)
{
	if (tState.vLockedCenter.has_value())
		return *tState.vLockedCenter;

	// 안쪽 원이 다 찬 틱에 고정
	if (iElapsedTicks >= tHazard.iTrackTicks)
		tState.vLockedCenter = vTargetFloorPos;

	return vTargetFloorPos;
}

PROJECTILE_POSE Get_ProjectilePose(const COMPILED_HAZARD& tHazard, VEC2 vSource, float fSourceHeight, VEC2 vCenterNow, uint32_t iElapsedTicks)
{
	PROJECTILE_POSE result{};
	result.vFacing = Normalize_OrRight(vCenterNow - vSource);

	// 추적 중: 출발점 공중에서 원을 바라보며 회전
	if (iElapsedTicks < tHazard.iTrackTicks)
	{
		result.vFloorPos = vSource;
		result.fHeight = fSourceHeight;
		return result;
	}

	// 고정 뒤: 충돌 틱 = iWarnTicks (활성 첫 틱). 고정 뒤에는 vCenterNow가 고정 위치다
	const uint32_t iFlightTicks = (tHazard.iWarnTicks > tHazard.iTrackTicks) ? tHazard.iWarnTicks - tHazard.iTrackTicks : 0;
	float fT = 1.f;
	if (iFlightTicks > 0)
		fT = (std::min)(1.f, static_cast<float>(iElapsedTicks - tHazard.iTrackTicks) / static_cast<float>(iFlightTicks));

	result.vFloorPos = vSource + (vCenterNow - vSource) * fT;
	result.fHeight = fSourceHeight * (1.f - fT);
	return result;
}

HAZARD_PHASE Get_HazardPhase(const COMPILED_HAZARD& tHazard, uint32_t iElapsedTicks)
{
	if (iElapsedTicks < tHazard.iWarnTicks)
		return HAZARD_PHASE::Warning;
	
	if(iElapsedTicks < (tHazard.iWarnTicks + tHazard.iActiveTicks))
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
			return Make_LineRect(vPos, vTarget, tPreset.fHalfWidth);
		}
		case HAZARD_KIND::Sector:
			return Make_Sector(vPos, vTarget, tPreset.fRadius, tPreset.fHalfAngleDeg);
	}
	assert(false);
	return std::nullopt;
}

NS_END
