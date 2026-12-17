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
	uint32_t    iIntervalMaxMs{ 0 };    // > iIntervalMs 면 주기를 [iIntervalMs, iIntervalMaxMs] 에서 매번 무작위 (방의 난수)
	float       fDrainPercent{ 10.f };  // 플레이어마다 빼앗는 HP %
	std::string strOrbPresetId;         // 줍기 프리셋 ID (회복 효과는 프리셋에 있다)
	float       fScatterMin{ 0.f };     // 떨어질 자리: 플레이어에서 이 거리 범위 (정규화 바닥 공간)
	float       fScatterMax{ 0.f };
	uint32_t    iMaxGauge{ 3 };         // 게이지 칸 수
	float       fSlowRatio{ 0.5f };     // 다 차면: 이동 속도 배율
	uint32_t    iDebuffMs{ 0 };         // 연타를 못 하면 이 시간 뒤 풀림
	uint32_t    iMashCount{ 0 };        // 연타 횟수
};

// 패턴과 상관없이 전투 중 주기적으로 장판을 만듦 (피우 마름모 투사체). 그로기·사망 중에는 쉬고, 패턴이 끊겨도 취소되지 않음
//  주기 : 처음 iFirstDelayMs 뒤, 그다음은 [iIntervalMinMs, iIntervalMaxMs] 무작위. 한 번에 iCount 개를 iStepMs(~iStepMaxMs 무작위) 간격으로
//  i 번째는 출발점이 vSourceStep × i 만큼 옮겨지고, 출발 높이는 vecSourceHeights 를 돌아가며 (비면 tSpawn 값)
//  패턴 연동 : vecOnPatternCategories 가 있으면 주기 대신, 그 분류의 패턴이 시작될 때 fChance 확률로 iFirstDelayMs 뒤 한 무더기
struct AMBIENT_SPAWN_DATA
{
	SPAWN_HAZARD_ACTION		tSpawn;
	uint32_t				iFirstDelayMs{ 0 };
	uint32_t				iIntervalMinMs{ 0 };
	uint32_t				iIntervalMaxMs{ 0 };
	uint32_t				iCount{ 1 };
	uint32_t				iStepMs{ 0 };
	uint32_t				iStepMaxMs{ 0 };		// > iStepMs 면 무더기 안 간격을 [iStepMs, iStepMaxMs] 에서 하나씩 무작위
	VEC2					vSourceStep{};
	std::vector<float>		vecSourceHeights;
	std::vector<PATTERN_CATEGORY>	vecOnPatternCategories;	// 비면 주기 모드
	float					fChance{ 1.f };					// 패턴 연동일 때 나올 확률 (0~1)
	uint32_t				iRerollMs{ 0 };					// > 0 이면 같은 패턴이 이만큼 더 이어질 때마다 확률을 다시 굴림 (긴 패턴)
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
	std::vector<AMBIENT_SPAWN_DATA>  vecAmbientSpawns;          // 패턴과 상관없이 전투 내내 주기적으로 생기는 장판 (피우 마름모)
};

NS_END