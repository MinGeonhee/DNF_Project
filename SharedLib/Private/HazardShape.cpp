#include "pch.h"
#include <cmath>
#include <numbers>
#include <algorithm>
#include "HazardShape.h"


NS_BEGIN(Shared)

bool Is_OverlapHazard(const HAZARD_GEOMETRY& tGeometry, VEC2 vPlayerFloorPos, float fPlayerRadius)
{
	VEC2 vLocal = To_FloorSpace(vPlayerFloorPos - tGeometry.vCenter);
	float fLengthsqr = vLocal.Dot(vLocal);
	float fLength = std::sqrt(fLengthsqr);
	float fReach = (tGeometry.fRadius + fPlayerRadius);

	switch (tGeometry.eShape)
	{
		case HAZARD_SHAPE::Circle:
			return fLengthsqr <= fReach * fReach;
		case HAZARD_SHAPE::Ring:
		{
			bool in = (fLength + fPlayerRadius) <= tGeometry.fInnerRadius;
			bool out = (fLength - fPlayerRadius) > tGeometry.fRadius;
			return !in && !out;
		}
		case HAZARD_SHAPE::Rect:
		{
			VEC2 vNormal{-tGeometry.vAxis.fY, tGeometry.vAxis.fX};
			float u = vLocal.Dot(tGeometry.vAxis);
			float v = vLocal.Dot(vNormal);
			VEC2 vNearest{ std::clamp(u, -tGeometry.vHalfSize.fX, tGeometry.vHalfSize.fX),
							std::clamp(v, -tGeometry.vHalfSize.fY, tGeometry.vHalfSize.fY) };
			VEC2 vDiff = VEC2{ u, v } - vNearest;
			return vDiff.Dot(vDiff) <= fPlayerRadius * fPlayerRadius;
		}
		case HAZARD_SHAPE::Sector:
		{
			// 바깥
			if (fLength > tGeometry.fRadius + fPlayerRadius)
				return false;
			// 꼭짓점 몸안
			if (fLength <= fPlayerRadius)
				return true;
			// 각도 안
			if ((vLocal / fLength).Dot(tGeometry.vAxis) >= std::cos(tGeometry.fHalfAngleRad))
				return true;

			// 변에 걸친경우
			VEC2 vLeft = Rotate(tGeometry.vAxis, tGeometry.fHalfAngleRad);
			VEC2 vRight = Rotate(tGeometry.vAxis, -tGeometry.fHalfAngleRad);
			return DistanceSq_ToSegment(vLocal, vLeft, tGeometry.fRadius) <= fPlayerRadius * fPlayerRadius ||
					DistanceSq_ToSegment(vLocal, vRight, tGeometry.fRadius) <= fPlayerRadius * fPlayerRadius;
					
		}
	}

	assert(false && "Is_OverlapHazard, unknown shape");
	return false;
}

HAZARD_GEOMETRY Make_LineRect(VEC2 vStartWorld, VEC2 vEndWorld, float fHalfWidth)
{
	HAZARD_GEOMETRY result{};
	VEC2 vDistance = To_FloorSpace(vEndWorld - vStartWorld);
	float fLength = std::sqrt(vDistance.Dot(vDistance));
	assert(fLength > 0);
	result.eShape = HAZARD_SHAPE::Rect;
	result.vCenter = (vStartWorld + vEndWorld) * 0.5f;
	result.vAxis = vDistance / fLength;
	result.vHalfSize = VEC2{ fLength * 0.5f, fHalfWidth };
	return result;
}

HAZARD_GEOMETRY Make_Sector(VEC2 vCenterWorld, VEC2 vFacingTargetWorld, float fRadius, float fHalfAngleDeg)
{
	HAZARD_GEOMETRY result{};
	VEC2 vDir = To_FloorSpace(vFacingTargetWorld - vCenterWorld);
	float fLength = std::sqrt(vDir.Dot(vDir));
	result.eShape = HAZARD_SHAPE::Sector;
	result.vCenter = vCenterWorld;
	// 같은 점이면 보스 기준 오른쪽
	result.vAxis = fLength > 0 ? vDir / fLength : VEC2{1, 0};
	result.fRadius = fRadius;
	result.fHalfAngleRad = Deg_To_Rad(fHalfAngleDeg);
	assert(0.f < fHalfAngleDeg && fHalfAngleDeg <= 180.f);
	return result;
}

NS_END