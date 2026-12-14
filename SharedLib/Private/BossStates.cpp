#include "pch.h"
#include "BossStates.h"

NS_BEGIN(Shared)

namespace
{
	// tContext가 멤버변수인데 어떻게 const 함수에서 수정이 가능한걸까?
	// const가 멤버변수 수정을 막는건 맞지만, 해당 변수 타입이 참조라면 참조 대상까지 const가 되지 않는다.
	struct ACTION_EXECUTOR
	{
		BOSS_CONTEXT& tContext;

		void operator()(const LOG_ACTION& tLog) const { tContext.vecOutEvents.push_back(LOG_EVENT{ tLog.strText }); }
		void operator()(const TELEPORT_ACTION& tTeleport) const {}
		void operator()(const CHASE_ACTION& tChase) const {}
		void operator()(const MOVE_TO_ACTION& tMoveTo) const {}
		void operator()(const STOP_MOVE_ACTION& tStop) const { tContext.Runtime.Mover.Stop(); }
	};
}

void CRepositionState::Enter(BOSS_CONTEXT& tCtx)
{
	const BOSS_RUNTIME& runtime = tCtx.Runtime;
	std::uniform_int_distribution<uint32_t> dist(runtime.iRepositionMinTicks, runtime.iRepositionMaxTicks);
	const uint32_t iWaitTicks = dist(tCtx.Rng);
	m_iWaitEndTick = tCtx.Input.iTick + iWaitTicks;

	MOVE_ORDER tOrder;
	tOrder.eGoal = MOVE_GOAL::ChaseNearest;
	tOrder.fSpeed = runtime.fWalkSpeed;
	tOrder.fStopDist = runtime.fApproachDist;
	tOrder.iEndTick = 0;
	tCtx.Runtime.Mover.Order(tOrder);
}

std::optional<COMBAT_STATE> CRepositionState::Step(BOSS_CONTEXT& tCtx)
{
	// 기다리는 중
	if (tCtx.Input.iTick < m_iWaitEndTick)
		return std::nullopt;

	// 고를 패턴이 있는가?
	SELECT_CONTEXT select = Make_SelectContext(tCtx);
	std::optional<size_t> result = tCtx.Runtime.Selector->Select(select, tCtx.Rng);
	if (result == std::nullopt)
		return std::nullopt;

	// pattern 번호
	size_t index = tCtx.Runtime.vecEntryToPattern[*result];
	const COMPILED_PATTERN &pattern = tCtx.Runtime.vecPatterns[index];
	tCtx.Runtime.Runner.Start(&pattern, tCtx.Input.iTick);
	tCtx.vecOutEvents.push_back(PATTERN_STARTED_EVENT{ pattern.strID });	
	return COMBAT_STATE::Execute;
}

void CRepositionState::Exit(BOSS_CONTEXT& tCtx)
{
	tCtx.Runtime.Mover.Stop();
}

SELECT_CONTEXT CRepositionState::Make_SelectContext(const BOSS_CONTEXT& tCtx) const
{
	SELECT_CONTEXT select;
	select.fHPRatio = tCtx.Runtime.fHp / tCtx.Runtime.fMaxHp;
	select.iTick = tCtx.Input.iTick;
	std::optional<NEAREST_PLAYER> tNearest = Find_NearestPlayer(tCtx.Input, tCtx.Runtime.vPos);
	select.fNearestPlayerDist = tNearest ? tNearest->fDist : std::numeric_limits<float>::max();
	return select;
}

void CExecuteState::Enter(BOSS_CONTEXT& tCtx)
{
}

std::optional<COMBAT_STATE> CExecuteState::Step(BOSS_CONTEXT& tCtx)
{
	m_vecFired.clear();
	tCtx.Runtime.Runner.Advance(tCtx.Input.iTick, m_vecFired);
	for (const ACTION_DATA* pAction : m_vecFired)
		Execute_Action(*pAction, tCtx);

	if (tCtx.Runtime.Runner.Is_Finished(tCtx.Input.iTick))
	{
		if (const COMPILED_PATTERN* pPattern = tCtx.Runtime.Runner.Get_Pattern())
		{
			tCtx.vecOutEvents.push_back(PATTERN_ENDED_EVENT{ pPattern->strID });
			return COMBAT_STATE::Reposition;
		}
	}
	return std::nullopt;
}

void CExecuteState::Exit(BOSS_CONTEXT& tCtx)
{
	tCtx.Runtime.Runner.Stop();
}

void CExecuteState::Execute_Action(const ACTION_DATA& tAction, BOSS_CONTEXT& tCtx)
{
	std::visit(ACTION_EXECUTOR{ tCtx }, tAction);
}

CCombatState::CCombatState()
{
	m_Inner.Add_State(COMBAT_STATE::Reposition, std::make_unique<CRepositionState>());
	m_Inner.Add_State(COMBAT_STATE::Execute, std::make_unique<CExecuteState>());
}

void CCombatState::Enter(BOSS_CONTEXT& tCtx)
{
	m_Inner.Start(COMBAT_STATE::Reposition, tCtx);
}

std::optional<BOSS_STATE> CCombatState::Step(BOSS_CONTEXT& tCtx)
{
	m_Inner.Step(tCtx);
	return std::nullopt;
}

void CCombatState::Exit(BOSS_CONTEXT& tCtx)
{
	m_Inner.Stop(tCtx);
}

NS_END