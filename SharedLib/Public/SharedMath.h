#pragma once

// [SharedLib] 엔진을 모른다. 표준 라이브러리만 쓴다.
// 바닥 평면 수학 타입과, 그 값에서 바로 계산되는 작은 함수들.
//  - 멤버 함수는 멤버 값에서 바로 계산되는 const 함수만 둔다. 결과를 저장(캐싱)하거나 상태를 바꾸는 함수는 넣지 않는다
//  - 필요해질 때 하나씩 추가한다 (쓰지 않는 함수를 미리 넣지 않는다)
//  - DirectXMath/SimpleMath를 쓰지 않는 이유: SimpleMath는 DXGI·Windows 타입을 끌고 오고,
//    XMFLOAT2는 연산자가 없어 결국 직접 써야 하며, 2D 몇 개 계산에는 SIMD 이득이 없다
//
// 좌표 규약 (FORMAT.md, ANIM_TOOL.md 5절과 같다)
//  - x: 좌우, y: 깊이 (화면 아래가 +), z: 높이
//  - 바닥 평면은 (x, y). 이 라이브러리의 2D 타입은 모두 바닥 평면이다.
//  - 단위: 월드 픽셀. 입력한 값이 변환 없이 그대로 월드 크기다.

#include <cmath>
#include <algorithm>
#include <numbers>
#include "SharedLib_Macro.h"

NS_BEGIN(Shared)

inline constexpr float PI = std::numbers::pi_v<float>;

// 바닥 평면 벡터 (x, y). 높이(z)는 들어가지 않는다
struct VEC2
{
	float		fX{ 0.f };
	float		fY{ 0.f };

	// 이항 연산자는 새 값을 돌려주고 자기 자신을 바꾸지 않는다. 복합 대입(+= 등)만 자기 자신을 바꾼다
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

// float * VEC2: 왼쪽이 float라 멤버로 만들 수 없어 자유 함수로 둔다.
// 나눗셈(float / VEC2)은 두지 않는다: 순서를 바꾸면 다른 계산이고 쓸 곳도 없다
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

	// offset만큼 옮긴 새 박스. 자기 자신은 바뀌지 않는다
	AABB2 Get_Moved(const VEC2& offset) const
	{
		return { vMin + offset, vMax + offset };
	}
};

inline float DistanceSq_ToSegment(const VEC2 &vPoint, const VEC2 &vDir, float fLength)
{
	float fT = std::clamp(vPoint.Dot(vDir), 0.f, fLength);
	VEC2 vNearest = vDir * fT;
	VEC2 vDiff = vPoint - vNearest;
	return vDiff.Dot(vDiff);
}

inline VEC2 Rotate(const VEC2& v, float fAngleRad)
{
	return VEC2{ v.fX * std::cos(fAngleRad) - v.fY * std::sin(fAngleRad),
				v.fX * std::sin(fAngleRad) + v.fY * std::cos(fAngleRad) };
}
inline constexpr float Deg_To_Rad(float fDeg)
{
	return fDeg * PI / 180.f;
}

NS_END
