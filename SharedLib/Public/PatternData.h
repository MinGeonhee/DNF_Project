#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <optional>
#include <variant>
#include <algorithm>
#include "SharedLib_Macro.h"

NS_BEGIN(Shared)

struct LOG_ACTION
{
	std::string strText;
};

using ACTION_DATA = std::variant<LOG_ACTION>;

struct TIMELINE_ACTION
{
	uint32_t iTimeMs{ 0 };
	ACTION_DATA data;
};

struct PATTERN_DATA
{
	std::string strID;
	uint32_t iLengthMs{ 0 };
	std::vector<TIMELINE_ACTION> vecActions;
};

// 실행용
struct TIMED_ACTION  
{
	uint32_t iTick{ 0 };
	ACTION_DATA data;
};

struct COMPILED_PATTERN
{
	std::string strID;
	uint32_t iLengthTicks{ 0 };
	std::vector<TIMED_ACTION> vecActions;
};

// 데이터는 ms 단위
// 실수 변환없이 올림 처리 정수로(iMs + iTickMs - 1)
inline uint32_t Ms_To_Ticks(uint32_t iMs, uint32_t iTickMs) {
	return (iMs + iTickMs - 1) / iTickMs;
}

std::optional<COMPILED_PATTERN> Compile_Pattern(const PATTERN_DATA& tData, uint32_t iTickMs, std::string* pOutError = nullptr);

NS_END
