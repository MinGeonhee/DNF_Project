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
#include "SharedLib_Macro.h"

NS_BEGIN(Shared)

struct BOSS_STEP_INPUT                          // 방이 매 틱 넘겨주는 값
{
	uint32_t                                        iTick{ 0 };
	const std::array<bool, MAX_PLAYERS>* pJoined{ nullptr };
	const std::array<PLAYER_INPUT, MAX_PLAYERS>* pPlayers{ nullptr };
};

struct BOSS_RUNTIME                             // 보스의 몸. CBoss가 소유, 상태들이 공유
{
	std::vector<COMPILED_PATTERN>   vecPatterns;            // 실행기가 빌려 감 (Create 뒤 크기 불변)
	std::vector<size_t>             vecEntryToPattern;      // 선택 항목 인덱스 → vecPatterns 인덱스
	std::optional<CPatternSelector> Selector;
	CTimelineRunner                 Runner;

	uint32_t                        iRepositionMinTicks{ 0 };   // BOSS_DATA의 ms를 Create에서 변환
	uint32_t                        iRepositionMaxTicks{ 0 };
	float                           fMaxHp{ 0.f };
	float                           fHp{ 0.f };
	VEC2                            vPos{};
};

struct BOSS_CONTEXT                             // 상태가 볼 수 있는 전부. 매 Step마다 만들어 넘김
{
	BOSS_RUNTIME& Runtime;
	const BOSS_STEP_INPUT& Input;
	std::mt19937& Rng;
	std::vector<ROOM_EVENT_DATA>& vecOutEvents;
};

class CCombatState;                             // Private/BossStates.h

class CBoss
{
private:
	CBoss() = default;

public:
	~CBoss();                                   // 상태 클래스가 불완전 타입이라 cpp에서 정의

	static std::unique_ptr<CBoss> Create(const BOSS_DATA& tData, const CConditionRegistry& tRegistry,
		uint32_t iTickMs, VEC2 vSpawnPos, std::string* pOutError = nullptr);

	void    Step(const BOSS_STEP_INPUT& tInput, std::mt19937& Rng, std::vector<ROOM_EVENT_DATA>& vecOutEvents);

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
	// 툴 테스트용 (HP 구간 패턴 확인)
	void                        Set_Hp(float fHp) {
		m_tRuntime.fHp = std::clamp(fHp, 0.0f, m_tRuntime.fMaxHp);
	}
private:
	static bool IsDuplicate(const PATTERN_DATA& pattern, const std::vector<COMPILED_PATTERN>& compilled) {
		for (size_t i = 0; i < compilled.size(); ++i)
		{
			if (pattern.strID == compilled[i].strID)
				return true;
		}
		return false;
	}
private:
	BOSS_RUNTIME                                m_tRuntime;
	CStateMachine<BOSS_CONTEXT, BOSS_STATE>     m_StateMachine;
	CCombatState* m_pCombat{ nullptr };   // 관찰용. 소유는 m_StateMachine
};

NS_END