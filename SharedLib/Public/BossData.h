#pragma once
#include <cstdint>
#include <vector>
#include <string>
#include "PatternData.h"
#include "CPatternSelector.h"
#include "SharedMath.h"

NS_BEGIN(Shared)

// 보스 데이터 JSON 하나
struct BOSS_DATA
{
	std::string                 strId;
	float                       fMaxHp{ 0.f };
	float						fWalkSpeed{ 0.f };			// 재정비 중 걷는 속도
	float						fApproachDist{ 0.f };		// 이만큼 가까우면 멈춤
	uint32_t                    iRepositionMinMs{ 0 };      // 패턴 사이 대기 범위
	uint32_t                    iRepositionMaxMs{ 0 };
	std::vector<PATTERN_DATA>   vecPatterns;                // 시간표들
	std::vector<PATTERN_ENTRY>  vecEntries;                 // 선택 정보들
	VEC2						vFootSize{};				// 발 밑 박스 사이즈
};

NS_END