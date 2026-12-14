#pragma once
#include <cstdint>
#include <cmath>
#include <algorithm>
#include <cassert>
#include <numbers>
#include "FloorShape.h"
#include "SharedMath.h"

NS_BEGIN(Shared)

enum class HAZARD_SHAPE : uint8_t
{
	Circle,     // fRadius
	Ring,       // fInnerRadius ~ fRadius. 안쪽은 안전지대
	Rect,       // vAxis 방향 회전 사각형. vHalfSize = (축 방향 반길이, 수직 방향 반폭)
	Sector,		// vCenter에서 vAxis 방향으로 ±fHalfAngleRad, 반지름 fRadius. 반원 = 반각 90도
};

// 판정에 필요한 전부. 위치는 월드, 크기와 방향은 정규화 공간 기준
struct HAZARD_GEOMETRY
{
	HAZARD_SHAPE eShape{ HAZARD_SHAPE::Circle };
	VEC2         vCenter{};                 // 월드
	VEC2         vAxis{ 1.f, 0.f };         // 정규화 공간의 단위 벡터 (Rect)
	float        fRadius{ 0.f };            // Circle 반지름, Ring 바깥 반지름
	float        fInnerRadius{ 0.f };       // Ring 안쪽 반지름
	VEC2         vHalfSize{};               // Rect
	float		 fHalfAngleRad{ 0.f };		// Sector. 0 < 반각 <= π
};

bool            Is_OverlapHazard(const HAZARD_GEOMETRY& tGeometry, VEC2 vPlayerFloorPos, float fPlayerRadius);
HAZARD_GEOMETRY Make_LineRect(VEC2 vStartWorld, VEC2 vEndWorld, float fHalfWidth);

// 부채꼴. 방향은 월드 목표 지점으로 준다 (보스 → 플레이어 같은 배치)
HAZARD_GEOMETRY Make_Sector(VEC2 vCenterWorld, VEC2 vFacingTargetWorld, float fRadius, float fHalfAngleDeg);

NS_END