#pragma once
#include "CPatternSelector.h"
#include "SharedLib_Macro.h"

NS_BEGIN(Shared)

// 서버와 툴이 같은 조건을 쓰도록 표준 조건을 한 번에 등록
// HpBelow / HpAbove : fParam = HP 비율 (0~1)
// Near / Far        : fParam = 가장 가까운 플레이어까지 거리 (월드 픽셀)
void Register_DefaultConditions(CConditionRegistry& tRegistry);

NS_END