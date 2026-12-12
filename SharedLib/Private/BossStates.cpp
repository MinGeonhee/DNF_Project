#include "pch.h"
#include "BossStates.h"

NS_BEGIN(Shared)

void CRepositionState::Enter(BOSS_CONTEXT& tCtx)
{
	const BOSS_RUNTIME& runtime = tCtx.Runtime;
	std::uniform_int_distribution<uint32_t> dist(runtime.iRepositionMinTicks, runtime.iRepositionMaxTicks);
	const uint32_t iWaitTicks = dist(tCtx.Rng);
	m_iWaitEndTick = tCtx.Input.iTick + iWaitTicks;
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
}

SELECT_CONTEXT CRepositionState::Make_SelectContext(const BOSS_CONTEXT& tCtx) const
{
	assert(tCtx.Input.pJoined && tCtx.Input.pPlayers);
	SELECT_CONTEXT select;
	select.fHPRatio = tCtx.Runtime.fHp / tCtx.Runtime.fMaxHp;
	select.iTick = tCtx.Input.iTick;
	select.fNearestPlayerDist = std::numeric_limits<float>::max();
	for (uint8_t i = 0; i < MAX_PLAYERS; ++i)
	{
		if (tCtx.Input.pJoined->at(i) == false)
			continue;
		
		VEC2 vDist = tCtx.Input.pPlayers->at(i).vFloorPos - tCtx.Runtime.vPos;
		float fSqrDist = vDist.Dot(vDist);
		if (fSqrDist < select.fNearestPlayerDist)
			select.fNearestPlayerDist = fSqrDist;
	}
	select.fNearestPlayerDist = std::sqrt(select.fNearestPlayerDist);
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
	std::visit([&](const LOG_ACTION& log)
		{
			tCtx.vecOutEvents.push_back(LOG_EVENT{ log.strText });
		}, tAction);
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