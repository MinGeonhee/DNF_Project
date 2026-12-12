#pragma once
#include <cstdint>
#include <vector>
#include <string>
#include "PatternData.h"
#include "CPatternSelector.h"
#include "SharedLib_Macro.h"

NS_BEGIN(Shared)

// 보스 데이터 JSON 하나
struct BOSS_DATA
{
	std::string                 strId;
	float                       fMaxHp{ 0.f };
	uint32_t                    iRepositionMinMs{ 0 };      // 패턴 사이 대기 범위
	uint32_t                    iRepositionMaxMs{ 0 };
	std::vector<PATTERN_DATA>   vecPatterns;                // 시간표들
	std::vector<PATTERN_ENTRY>  vecEntries;                 // 선택 정보들
};

NS_END