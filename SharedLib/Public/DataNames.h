#pragma once
#include <optional>
#include <string>
#include "HazardData.h"
#include "PatternData.h"
#include "PickupData.h"
#include "CPatternSelector.h"

// 데이터 파일(JSON)에 쓰는 enum 이름표. 로더·저장·툴 콤보가 모두 이 표 하나를 쓴다 (이름이 한 곳에만 있게)
// 표 순서 = 툴 콤보 순서. 이름을 바꾸면 기존 데이터 파일을 못 읽으니 바꾸지 않는다

NS_BEGIN(Shared)

template<typename ENUM>
struct ENUM_NAME
{
	ENUM		eValue;
	const char*	pName;
};

inline constexpr ENUM_NAME<HAZARD_KIND> HAZARD_KIND_NAMES[] = {
	{ HAZARD_KIND::Circle, "Circle" }, { HAZARD_KIND::Ring, "Ring" }, { HAZARD_KIND::Box, "Box" },
	{ HAZARD_KIND::Line, "Line" }, { HAZARD_KIND::Sector, "Sector" },
};

inline constexpr ENUM_NAME<HAZARD_TRACK> HAZARD_TRACK_NAMES[] = {
	{ HAZARD_TRACK::None, "None" }, { HAZARD_TRACK::Player, "Player" }, { HAZARD_TRACK::Boss, "Boss" },
};

inline constexpr ENUM_NAME<HAZARD_FILL> HAZARD_FILL_NAMES[] = {
	{ HAZARD_FILL::None, "None" }, { HAZARD_FILL::InsideOut, "InsideOut" }, { HAZARD_FILL::OutsideIn, "OutsideIn" },
	{ HAZARD_FILL::Sweep, "Sweep" }, { HAZARD_FILL::Steady, "Steady" },
};

inline constexpr ENUM_NAME<MOVE_ANCHOR> MOVE_ANCHOR_NAMES[] = {
	{ MOVE_ANCHOR::World, "World" }, { MOVE_ANCHOR::NearestPlayer, "NearestPlayer" }, { MOVE_ANCHOR::MapCenter, "MapCenter" },
	{ MOVE_ANCHOR::MapLeft, "MapLeft" }, { MOVE_ANCHOR::MapRight, "MapRight" }, { MOVE_ANCHOR::MapRandomSide, "MapRandomSide" },
	{ MOVE_ANCHOR::Self, "Self" }, { MOVE_ANCHOR::SelfRandom, "SelfRandom" }, { MOVE_ANCHOR::SelfTowardCenter, "SelfTowardCenter" },
	{ MOVE_ANCHOR::OppositeSide, "OppositeSide" }, { MOVE_ANCHOR::RandomSideAtPlayer, "RandomSideAtPlayer" },
	{ MOVE_ANCHOR::NearestPlayerRandomSide, "NearestPlayerRandomSide" }, { MOVE_ANCHOR::SelfAtPlayerDepth, "SelfAtPlayerDepth" },
	{ MOVE_ANCHOR::MapRandom, "MapRandom" },
};
static_assert(std::size(MOVE_ANCHOR_NAMES) == static_cast<size_t>(MOVE_ANCHOR::END), "MOVE_ANCHOR 이름표가 enum 과 다르다");

inline constexpr ENUM_NAME<PATTERN_CATEGORY> PATTERN_CATEGORY_NAMES[] = {
	{ PATTERN_CATEGORY::Strong, "Strong" }, { PATTERN_CATEGORY::Medium, "Medium" }, { PATTERN_CATEGORY::Weak, "Weak" },
};

inline constexpr ENUM_NAME<PICKUP_EFFECT> PICKUP_EFFECT_NAMES[] = {
	{ PICKUP_EFFECT::None, "None" }, { PICKUP_EFFECT::HealPercent, "HealPercent" }, { PICKUP_EFFECT::Barrier, "Barrier" },
};

template<typename ENUM, size_t N>
std::optional<ENUM> Enum_From_Name(const ENUM_NAME<ENUM>(&arrTable)[N], const std::string& strName)
{
	for (const ENUM_NAME<ENUM>& tEntry : arrTable)
		if (strName == tEntry.pName)
			return tEntry.eValue;
	return std::nullopt;
}

template<typename ENUM, size_t N>
const char* Enum_To_Name(const ENUM_NAME<ENUM>(&arrTable)[N], ENUM eValue)
{
	for (const ENUM_NAME<ENUM>& tEntry : arrTable)
		if (eValue == tEntry.eValue)
			return tEntry.pName;
	return "?";
}

NS_END
