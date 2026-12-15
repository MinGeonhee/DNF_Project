#pragma once
#include "SharedMath.h"


NS_BEGIN(Shared)

// TODO - 원해상도 스크린샷으로 측정 필요
inline constexpr float FLOOR_DEPTH_SCALE = 0.3f;

// 월드 차이 벡터 -> 정규화 바닥 공간. 위치가 아니라 "차이"만 변환한다
inline VEC2 To_FloorSpace(VEC2 vWorldDiff)
{
	return VEC2{ vWorldDiff.fX, vWorldDiff.fY / FLOOR_DEPTH_SCALE };
}
inline VEC2 From_FloorSpace(VEC2 vFloorDiff)
{
	return VEC2{ vFloorDiff.fX, vFloorDiff.fY * FLOOR_DEPTH_SCALE };
}

NS_END