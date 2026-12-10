#pragma once

// [SharedLib] 엔진을 모른다. 표준 라이브러리만 쓴다.
// 바닥 평면 수학 타입.
//
// 좌표 규약 (FORMAT.md, ANIM_TOOL.md 5절과 같다)
//  - x: 좌우, y: 깊이 (화면 아래가 +), z: 높이
//  - 바닥 평면은 (x, y). 이 라이브러리의 2D 타입은 모두 바닥 평면이다.
//  - 단위: 월드 픽셀. 입력한 값이 변환 없이 그대로 월드 크기다.

#include "SharedLib_Macro.h"

NS_BEGIN(Shared)
// 바닥 평면 벡터 (x, y). 높이(z)는 들어가지 않는다
struct VEC2
{
	float		fX{ 0.f };
	float		fY{ 0.f };

	VEC2 operator +(const VEC2& other) const
	{
		return { fX + other.fX, fY + other.fY };
	}
	VEC2 operator -(const VEC2& other) const
	{
		return { fX - other.fX, fY - other.fY };
	}
	VEC2& operator+=(const VEC2& other)
	{
		fX += other.fX;
		fY += other.fY;
		return *this;
	}
	VEC2& operator-=(const VEC2& other)
	{
		fX -= other.fX;
		fY -= other.fY;
		return *this;
	}
	VEC2 operator*(const float value) const
	{
		return { fX * value, fY * value };
	}
	VEC2& operator*=(const float value)
	{
		fX *= value;
		fY *= value;
		return *this;
	}
	VEC2 operator/(const float value) const
	{
		return { fX / value, fY / value };
	}
	VEC2& operator/=(const float value)
	{
		fX /= value;
		fY /= value;
		return *this;
	}
	float Dot(const VEC2& other) const
	{
		return fX * other.fX + fY * other.fY;
	}
};

inline VEC2 operator*(float value, const VEC2& v)
{
	return v * value;
}

// 바닥 평면의 축 정렬 박스.
// 불변식: vMin.fX <= vMax.fX, vMin.fY <= vMax.fY
struct AABB2
{
	VEC2		vMin;
	VEC2		vMax;

	VEC2 Get_Half() const
	{
		return (vMax - vMin) * 0.5f;
	}

	VEC2 Get_Center() const
	{
		return vMin + Get_Half();
	}

	AABB2 Get_Moved(const VEC2& offset) const
	{
		return { vMin + offset, vMax + offset };
	}
};
NS_END
