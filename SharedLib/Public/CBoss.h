#pragma once
#include <array>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <vector>
#include "BossData.h"
#include "BossTypes.h"
#include "CPatternSelector.h"
#include "CStateMachine.h"
#include "CTimelineRunner.h"
#include "RoomEvent.h"
#include "RoomTypes.h"
#include "CBossMover.h"
#include "BossRequest.h"
#include "SharedLib_Macro.h"

NS_BEGIN(Shared)

class CHazardTable;
class CPickupTable;
class IBossGimmick;                             // Private/BossGimmicks.h

struct BOSS_RUNTIME                             // 보스의 몸. CBoss가 소유, 상태들이 공유
{
	std::vector<COMPILED_PATTERN>   vecPatterns;            // 실행기가 빌려 감 (Create 뒤 크기 불변)
	std::vector<size_t>             vecEntryToPattern;      // 선택 항목 인덱스 → vecPatterns 인덱스
	std::optional<CPatternSelector> Selector;
	CTimelineRunner                 Runner;
	CBossMover						Mover;

	uint32_t                        iRepositionMinTicks{ 0 };   // BOSS_DATA의 ms를 Create에서 변환
	uint32_t                        iRepositionMaxTicks{ 0 };
	uint32_t                        iRecoverTicks{ 0 };
	uint32_t						iTickMs{ 0 };				// Create채우기, 액션 시간 ms -> 틱변환용
	uint32_t						iNextRunId{ 1 };			// 0 = 패턴 무관
	uint32_t						iCurrentRunId{ 0 };			// 지금 실행 중인 패턴의 번호
	float                           fMaxHp{ 0.f };
	float                           fHp{ 0.f };
	float							fWalkSpeed{ 0.f };
	float							fApproachDist{ 0.f };
	float							fTickSec{ 0.f };
	VEC2                            vPos{};
	VEC2							vFootSize{};
	std::vector<VEC2>				vecRecentRandom;			// SelfRandom 으로 최근에 고른 점 (겹치지 않게). 패턴 시작마다 비움
	std::vector<std::pair<uint32_t, int32_t>>	vecLaneGroups;	// 무작위 줄 : (iLaneGroup, 고른 줄 번호). 패턴 시작마다 비움
	std::vector<int32_t>			vecRecentLanes;				// 최근에 고른 줄 (동시에 진행 중일 줄과 겹치지 않게). 패턴 시작마다 비움
	std::vector<std::string>		vecSignals;					// 이번 Step 에 시간표가 보낸 기믹 신호 (SIGNAL_ACTION). CBoss 가 기믹에 알리고 비움
	uint32_t						iGroggyRequestTicks{ 0 };	// > 0 = 기믹이 이번 Step 에 그로기를 요청 (그 길이). CBoss 가 처리하고 0으로
	uint32_t						iGroggyTicks{ 0 };			// 지금 그로기 길이 (0 = 밖에서 바꿀 때까지)
};

struct BOSS_CONTEXT                             // 상태가 볼 수 있는 전부. 매 Step마다 만들어 넘김
{
	BOSS_RUNTIME& Runtime;
	const BOSS_STEP_INPUT& Input;
	std::mt19937& Rng;
	std::vector<ROOM_EVENT_DATA>&	vecOutEvents;
	std::vector<BOSS_REQUEST>&		vecOutRequests;
};

class CCombatState;                             // Private/BossStates.h

class CBoss
{
private:
	CBoss() = default;

public:
	~CBoss();                                   // 상태 클래스가 불완전 타입이라 cpp에서 정의

	// pHazards·pPickups는 방(ROOM_DESC)에 넘기는 것과 같은 표여야 한다. 장판·기믹이 없는 보스는 nullptr 가능
	static std::unique_ptr<CBoss> Create(const BOSS_DATA& tData, const CConditionRegistry& tRegistry,
		const CHazardTable* pHazards, const CPickupTable* pPickups,
		uint32_t iTickMs, VEC2 vSpawnPos, std::string* pOutError = nullptr);

	void    Step(const BOSS_STEP_INPUT& tInput, std::mt19937& Rng, std::vector<ROOM_EVENT_DATA>& vecOutEvents, std::vector<BOSS_REQUEST>& vecOutRequests);

	std::optional<BOSS_STATE>   Get_State() const {
		return m_StateMachine.Get_Current();
	}
	// 전투 중이 아니면 없음
	std::optional<COMBAT_STATE> Get_CombatState() const;
	float                       Get_HpRatio() const {
		return m_tRuntime.fHp / m_tRuntime.fMaxHp;
	}
	VEC2                        Get_Pos() const {
		return m_tRuntime.vPos;
	}
	// 플레이어 대미지 (방이 PLAYER_INPUT 누적값의 차이로 부른다). HP 0이면 다음 Step에 사망 상태로
	void                        Apply_Damage(float fDamage);
	// 툴 테스트용 (HP 구간 패턴 확인)
	void                        Set_Hp(float fHp) {
		m_tRuntime.fHp = std::clamp(fHp, 0.0f, m_tRuntime.fMaxHp);
	}
private:
	BOSS_RUNTIME                                m_tRuntime;
	CStateMachine<BOSS_CONTEXT, BOSS_STATE>     m_StateMachine;
	CCombatState* m_pCombat{ nullptr };   // 관찰용. 소유는 m_StateMachine
	std::vector<std::unique_ptr<IBossGimmick>>  m_vecGimmicks;         // 기믹 부품 (데이터에 있는 것만)
};

NS_END