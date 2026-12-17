#pragma once
#include "CBoss.h"

NS_BEGIN(Shared)

using BOSS_STATE_BASE = IState<BOSS_CONTEXT, BOSS_STATE>;

// 장판 생성 액션 하나를 실행 (패턴 실행기·기믹 공용). iOwnerRunId = 0 이면 패턴 무관
void Execute_HazardSpawn(const SPAWN_HAZARD_ACTION& tSpawn, BOSS_CONTEXT& tCtx, uint32_t iOwnerRunId);
using COMBAT_STATE_BASE = IState<BOSS_CONTEXT, COMBAT_STATE>;

// ── 전투 하위 상태 ──
class CRepositionState final : public COMBAT_STATE_BASE
{
public:
	void                        Enter(BOSS_CONTEXT& tCtx) override;    // 난수로 대기 끝 틱 정하기
	std::optional<COMBAT_STATE> Step(BOSS_CONTEXT& tCtx) override;     // 시간 되면 선택 → 실행기 시작 → Execute
	void                        Exit(BOSS_CONTEXT& tCtx) override;

private:
	SELECT_CONTEXT  Make_SelectContext(const BOSS_CONTEXT& tCtx) const;   // HP 비율, 틱, 가장 가까운 플레이어 거리
	uint32_t        m_iWaitEndTick{ 0 };
	uint32_t        m_iWalkStartTick{ 0 };	// 이 틱부터 걷기 (BOSS_RUNTIME::iRecoverTicks)
	bool            m_isWalking{ false };
};

class CExecuteState final : public COMBAT_STATE_BASE
{
public:
	void                        Enter(BOSS_CONTEXT& tCtx) override;
	std::optional<COMBAT_STATE> Step(BOSS_CONTEXT& tCtx) override;     // Advance → 액션 처리 → 끝나면 PATTERN_ENDED, Reposition
	void                        Exit(BOSS_CONTEXT& tCtx) override;     // 실행기 Stop (중간에 끊겨도 안전)

private:
	void    Execute_Action(const ACTION_DATA& tAction, BOSS_CONTEXT& tCtx);   // std::visit
	std::vector<const ACTION_DATA*>  m_vecFired;                       // Advance 출력 재사용
};

// ── 보스 큰 상태 ──
class CCombatState final : public BOSS_STATE_BASE
{
public:
	CCombatState();                                                    // 안쪽 머신에 Reposition, Execute 등록

	void                        Enter(BOSS_CONTEXT& tCtx) override;    // 안쪽 Start(Reposition)
	std::optional<BOSS_STATE>   Step(BOSS_CONTEXT& tCtx) override;     // 안쪽 Step
	void                        Exit(BOSS_CONTEXT& tCtx) override;     // 안쪽 Stop

	std::optional<COMBAT_STATE> Get_Current() const {
		return m_Inner.Get_Current();
	}

private:
	CStateMachine<BOSS_CONTEXT, COMBAT_STATE>   m_Inner;
};

// 그로기 : BOSS_RUNTIME::iGroggyTicks 동안 (0 이면 밖에서 바꿀 때까지) 아무것도 하지 않고 전투로 돌아감
class CGroggyState final : public BOSS_STATE_BASE
{
public:
	void                        Enter(BOSS_CONTEXT& tCtx) override {
		m_iEndTick = tCtx.Runtime.iGroggyTicks > 0 ? tCtx.Input.iTick + tCtx.Runtime.iGroggyTicks : 0;
	}
	std::optional<BOSS_STATE>	Step(BOSS_CONTEXT& tCtx) override {
		if (m_iEndTick > 0 && tCtx.Input.iTick >= m_iEndTick)
			return BOSS_STATE::Combat;
		return std::nullopt;
	}
	void                        Exit(BOSS_CONTEXT& tCtx) override { tCtx.Runtime.iGroggyTicks = 0; }
private:
	uint32_t					m_iEndTick{ 0 };
};
class CDeadState   final : public BOSS_STATE_BASE
{
public:
	void                        Enter(BOSS_CONTEXT& tCtx) override {}
	std::optional<BOSS_STATE>	Step(BOSS_CONTEXT& tCtx) override { return std::nullopt; }
	void                        Exit(BOSS_CONTEXT& tCtx) override {}
};

NS_END