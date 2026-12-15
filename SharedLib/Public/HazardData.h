#pragma once
#include <string>
#include <cstdint>
#include <optional>
#include "HazardShape.h"
#include "SharedMath.h"

NS_BEGIN(Shared)

enum class HAZARD_KIND : uint8_t     // 프리셋이 정하는 배치 방식. 판정 모양(HAZARD_SHAPE)으로 바뀐다
{
	Circle,     // → Circle
	Ring,       // → Ring
	Box,        // → Rect (축 정렬)
	Line,       // → Rect (시작·끝점, Make_LineRect)
	Sector,     // → Sector (Make_Sector)
};

enum class HAZARD_FILL : uint8_t     // 클라 그리기 전용. 판정과 무관
{
	None, InsideOut, OutsideIn, Sweep,
};

inline constexpr float HIT_HEIGHT_UNLIMITED = 100000.f;   // 점프로 못 피함

struct HAZARD_PRESET
{
	std::string strId;
	HAZARD_KIND eKind{ HAZARD_KIND::Circle };

	// 모양 크기 (정규화 공간 단위). 종류에 맞는 것만 쓴다
	float       fRadius{ 0.f };         // Circle, Ring 바깥, Sector
	float       fInnerRadius{ 0.f };    // Ring
	VEC2        vHalfSize{};            // Box
	float       fHalfWidth{ 0.f };      // Line
	float       fHalfAngleDeg{ 0.f };   // Sector

	// 시간
	uint32_t    iWarnMs{ 0 };           // 경고(채움) 시간
	uint32_t    iActiveMs{ 0 };         // 0 = 한 틱 폭발
	uint32_t    iRehitMs{ 0 };          // 0 = 활성 동안 한 번만

	// 판정
	float       fDamage{ 0.f };
	float       fHitHeight{ HIT_HEIGHT_UNLIMITED };   // 플레이어 높이가 이보다 크면 안 맞음 (jumpwarning 계열)

	// 그리기
	HAZARD_FILL eFill{ HAZARD_FILL::InsideOut };
	std::string strVisualId;            // 예: "labyrinth_circle", "warningfloor_circle1000"
};

struct COMPILED_HAZARD
{
	HAZARD_PRESET   tData;          // 원본 (크기·대미지·그리기 정보)
	uint32_t        iWarnTicks{ 0 };
	uint32_t        iActiveTicks{ 1 };  // 최소 1 (0ms = 한 틱)
	uint32_t        iRehitTicks{ 0 };
};

struct HAZARD_TARGET
{
	VEC2 vFloorPos{};
	float fRadius{ 0.f };
	float fHeight{ 0.f };
};

enum class HAZARD_PHASE : uint8_t
{
	Warning,
	Active,
	Finished
};

HAZARD_PHASE Get_HazardPhase(const COMPILED_HAZARD& tHazrd, uint32_t iElapsedTicks);
bool Is_HitTick(const COMPILED_HAZARD& tHazard, uint32_t iElapsedTicks);
bool Is_HitByHazard(const COMPILED_HAZARD& tHazard, const HAZARD_GEOMETRY& tGeometry,
	uint32_t iElapsedTicks, const HAZARD_TARGET& tTarget);
std::optional<HAZARD_GEOMETRY> Build_HazardGeometry(const HAZARD_PRESET& tPreset, VEC2 vPos, VEC2 vTarget);

NS_END