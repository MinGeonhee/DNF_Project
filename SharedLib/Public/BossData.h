#pragma once
#include <cstdint>
#include <vector>
#include <string>
#include <optional>
#include "PatternData.h"
#include "CPatternSelector.h"
#include "SharedMath.h"

NS_BEGIN(Shared)

// 피우 기믹 (D38): 일정 시간마다 플레이어마다 HP를 빼앗아 구슬로 떨어뜨린다.
// 아무도 못 주운 구슬은 보스가 흡수해 게이지("스며드는 고통")가 오르고, 다 차면 둔화 + 연타 해제
struct PAIN_GIMMICK_DATA
{
	uint32_t    iFirstDelayMs{ 0 };     // 전투 시작 후 첫 흡수까지
	uint32_t    iIntervalMs{ 0 };       // 흡수 주기 (0이면 생성 실패)
	float       fDrainPercent{ 10.f };  // 플레이어마다 빼앗는 HP %
	std::string strOrbPresetId;         // 줍기 프리셋 ID (회복 효과는 프리셋에 있다)
	float       fScatterMin{ 0.f };     // 떨어질 자리: 플레이어에서 이 거리 범위 (정규화 바닥 공간)
	float       fScatterMax{ 0.f };
	uint32_t    iMaxGauge{ 3 };         // 게이지 칸 수
	float       fSlowRatio{ 0.5f };     // 다 차면: 이동 속도 배율
	uint32_t    iDebuffMs{ 0 };         // 연타를 못 하면 이 시간 뒤 풀림
	uint32_t    iMashCount{ 0 };        // 연타 횟수
};

// 보스 데이터 JSON 하나
struct BOSS_DATA
{
	std::string                 strId;
	float                       fMaxHp{ 0.f };
	float						fWalkSpeed{ 0.f };			// 재정비 중 걷는 속도
	float						fApproachDist{ 0.f };		// 이만큼 가까우면 멈춤
	uint32_t                    iRepositionMinMs{ 0 };      // 패턴 사이 대기 범위
	uint32_t                    iRepositionMaxMs{ 0 };
	uint32_t                    iRecoverMs{ 0 };            // 패턴이 끝나고 걷기 시작할 때까지 서 있는 시간 (끝 동작 클립 길이)
	std::vector<PATTERN_DATA>   vecPatterns;                // 시간표들
	std::vector<PATTERN_ENTRY>  vecEntries;                 // 선택 정보들
	VEC2						vFootSize{};				// 발 밑 박스 사이즈

	// 기믹 부품 (D28 조합). 없는 보스는 비워 둔다
	std::optional<PAIN_GIMMICK_DATA> optPainGimmick;
};

NS_END