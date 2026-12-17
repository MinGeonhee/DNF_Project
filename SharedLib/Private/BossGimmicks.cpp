#include "pch.h"
#include "BossGimmicks.h"
#include "CTileGrid.h"
#include "BossStates.h"
#include <algorithm>

NS_BEGIN(Shared)

CPainGimmick::CPainGimmick(const PAIN_GIMMICK_DATA& tData, uint32_t iTickMs)
	: m_tData(tData)
	, m_iTickMs(iTickMs)
	, m_iFirstDelayTicks(Ms_To_Ticks(tData.iFirstDelayMs, iTickMs))
{
}

void CPainGimmick::Step(BOSS_CONTEXT& tCtx, bool bActive)
{
	// 결과는 그로기 중에도 받는다 (구슬 수명은 보스 상태와 상관없이 흐른다)
	Handle_Notices(tCtx);

	if (bActive == false)
		return;

	if (m_iNextDrainTick.has_value() == false)
		m_iNextDrainTick = tCtx.Input.iTick + m_iFirstDelayTicks;

	if (tCtx.Input.iTick < *m_iNextDrainTick)
		return;

	// 주기 : 최대가 있으면 [최소, 최대] 무작위 (방의 난수라 서버·툴이 같은 시드면 같음)
	const uint32_t iIntervalMs = m_tData.iIntervalMaxMs > m_tData.iIntervalMs
		? std::uniform_int_distribution<uint32_t>(m_tData.iIntervalMs, m_tData.iIntervalMaxMs)(tCtx.Rng)
		: m_tData.iIntervalMs;
	m_iNextDrainTick = tCtx.Input.iTick + Ms_To_Ticks(iIntervalMs, m_iTickMs);
	Drain_Players(tCtx);
}

void CPainGimmick::Handle_Notices(BOSS_CONTEXT& tCtx)
{
	if (tCtx.Input.pNotices == nullptr)
		return;

	for (const BOSS_NOTICE& notice : *tCtx.Input.pNotices)
	{
		const PICKUP_EXPIRED_NOTICE* pExpired = std::get_if<PICKUP_EXPIRED_NOTICE>(&notice);
		if (pExpired == nullptr || pExpired->iTag != TAG)
			continue;           // 주운 것(TAKEN)은 회복이 끝이라 기믹이 할 일 없음

		// 놓친 구슬 = 보스가 흡수
		++m_iGauge;
		tCtx.vecOutEvents.push_back(GIMMICK_GAUGE_EVENT{ GIMMICK_ID, m_iGauge, m_tData.iMaxGauge });
		if (m_iGauge < m_tData.iMaxGauge)
			continue;

		// 다 참: 참가 중인 플레이어 전원 둔화 + 연타
		uint8_t iMask = 0;
		for (uint8_t i = 0; i < MAX_PLAYERS; ++i)
		{
			if ((*tCtx.Input.pJoined)[i])
				iMask |= static_cast<uint8_t>(1u << i);
		}
		tCtx.vecOutEvents.push_back(PLAYER_DEBUFF_EVENT{ iMask, m_tData.fSlowRatio, m_tData.iDebuffMs, m_tData.iMashCount });

		m_iGauge = 0;
		tCtx.vecOutEvents.push_back(GIMMICK_GAUGE_EVENT{ GIMMICK_ID, m_iGauge, m_tData.iMaxGauge });
	}
}

void CPainGimmick::Drain_Players(BOSS_CONTEXT& tCtx)
{
	for (uint8_t iSlot = 0; iSlot < MAX_PLAYERS; ++iSlot)
	{
		if ((*tCtx.Input.pJoined)[iSlot] == false)
			continue;

		const VEC2 vPlayerPos = (*tCtx.Input.pPlayers)[iSlot].vFloorPos;
		tCtx.vecOutEvents.push_back(PLAYER_DRAINED_EVENT{ iSlot, m_tData.fDrainPercent });

		PICKUP_SPAWN_REQUEST request{};
		request.strPresetId = m_tData.strOrbPresetId;
		request.vPos = Pick_Landing(tCtx, vPlayerPos);
		request.iSourceSlot = iSlot;            // 그 플레이어 몸에서 튀어나온다 (연출은 클라 화면 기준)
		request.iVisibleMask = VISIBLE_ALL;     // 누구나 주울 수 있다. 회복은 주운 사람만 (D19)
		request.iTag = TAG;
		tCtx.vecOutRequests.push_back(request);
	}
}

VEC2 CPainGimmick::Pick_Landing(BOSS_CONTEXT& tCtx, VEC2 vPlayerPos)
{
	// 정규화 바닥 공간에서 고리 모양으로 고르고 월드로 되돌린다 (화면에서 플레이어 둘레로 고르게 보이게)
	std::uniform_real_distribution<float> angleDist(0.f, 2.f * PI);
	std::uniform_real_distribution<float> radiusDist(m_tData.fScatterMin, m_tData.fScatterMax);

	constexpr int MAX_TRY = 8;
	for (int i = 0; i < MAX_TRY; ++i)
	{
		const float fAngle = angleDist(tCtx.Rng);
		const float fRadius = radiusDist(tCtx.Rng);
		const VEC2 vCandidate = vPlayerPos + From_FloorSpace(VEC2{ std::cos(fAngle) * fRadius, std::sin(fAngle) * fRadius });
		if (tCtx.Input.pGrid == nullptr || tCtx.Input.pGrid->Is_BlockedAt(vCandidate) == false)
			return vCandidate;
	}

	// 벽에 둘러싸인 경우: 플레이어 발밑 (플레이어가 서 있는 칸은 이동 가능)
	return vPlayerPos;
}

CAmbientSpawner::CAmbientSpawner(const AMBIENT_SPAWN_DATA& tData, uint32_t iTickMs, const std::vector<PATTERN_ENTRY>& vecEntries)
	: m_tData(tData)
	, m_vecEntries(vecEntries)
	, m_iTickMs(iTickMs)
{
}

void CAmbientSpawner::On_PatternStarted(BOSS_CONTEXT& tCtx, const std::string& strPatternId)
{
	if (m_tData.vecOnPatternCategories.empty())
		return;		// 주기 모드
	const auto iter = std::find_if(m_vecEntries.begin(), m_vecEntries.end(), [&](const PATTERN_ENTRY& e) { return e.strPatternID == strPatternId; });
	if (iter == m_vecEntries.end())
		return;
	const auto& vecCats = m_tData.vecOnPatternCategories;
	if (std::find(vecCats.begin(), vecCats.end(), iter->eCategory) == vecCats.end())
		return;
	// 긴 패턴이면 iRerollMs 마다 다시 굴림 (패턴이 끝나면 멈춤)
	if (m_tData.iRerollMs > 0)
		m_iRerollTick = tCtx.Input.iTick + Ms_To_Ticks(m_tData.iRerollMs, m_iTickMs);
	if (Roll(tCtx))
		Push_Burst(tCtx.Input.iTick + Ms_To_Ticks(m_tData.iFirstDelayMs, m_iTickMs), tCtx);
}

void CAmbientSpawner::On_PatternEnded(BOSS_CONTEXT& tCtx)
{
	m_iRerollTick.reset();
}

bool CAmbientSpawner::Roll(BOSS_CONTEXT& tCtx) const
{
	// 확률 : 방의 난수 (서버·툴이 같은 시드면 같음)
	return std::uniform_real_distribution<float>(0.f, 1.f)(tCtx.Rng) < m_tData.fChance;
}

void CAmbientSpawner::Push_Burst(uint32_t iStartTick, BOSS_CONTEXT& tCtx)
{
	// 무더기 안 간격 : 최대가 있으면 하나씩 [iStepMs, iStepMaxMs] 무작위로 쌓음
	uint32_t iOffsetMs = 0;
	for (uint32_t i = 0; i < m_tData.iCount; ++i)
	{
		if (i > 0)
			iOffsetMs += m_tData.iStepMaxMs > m_tData.iStepMs
				? std::uniform_int_distribution<uint32_t>(m_tData.iStepMs, m_tData.iStepMaxMs)(tCtx.Rng)
				: m_tData.iStepMs;
		m_vecPending.push_back({ iStartTick + Ms_To_Ticks(iOffsetMs, m_iTickMs), i });
	}
}

uint32_t CAmbientSpawner::Pick_IntervalTicks(BOSS_CONTEXT& tCtx) const
{
	const uint32_t iMs = std::uniform_int_distribution<uint32_t>(m_tData.iIntervalMinMs, (std::max)(m_tData.iIntervalMinMs, m_tData.iIntervalMaxMs))(tCtx.Rng);
	return Ms_To_Ticks(iMs, m_iTickMs);
}

void CAmbientSpawner::Step(BOSS_CONTEXT& tCtx, bool bActive)
{
	// 그로기·사망 중에는 새로 만들지 않고, 기다리던 무더기도 버림 (전투로 돌아오면 첫 지연부터 다시)
	if (bActive == false)
	{
		m_iNextTick.reset();
		m_iRerollTick.reset();
		m_vecPending.clear();
		return;
	}

	// 패턴 연동 : 같은 패턴이 길게 이어지면 다시 굴림 (패턴 중간이라 지연 없이 바로)
	if (m_iRerollTick.has_value() && tCtx.Input.iTick >= *m_iRerollTick)
	{
		m_iRerollTick = tCtx.Input.iTick + Ms_To_Ticks(m_tData.iRerollMs, m_iTickMs);
		if (Roll(tCtx))
			Push_Burst(tCtx.Input.iTick, tCtx);
	}

	// 주기 모드 (패턴 연동 모드는 On_PatternStarted 가 무더기를 넣음)
	if (m_tData.vecOnPatternCategories.empty())
	{
		if (m_iNextTick.has_value() == false)
			m_iNextTick = tCtx.Input.iTick + Ms_To_Ticks(m_tData.iFirstDelayMs, m_iTickMs);

		if (tCtx.Input.iTick >= *m_iNextTick)
		{
			Push_Burst(tCtx.Input.iTick, tCtx);
			m_iNextTick = tCtx.Input.iTick + Pick_IntervalTicks(tCtx);
		}
	}

	// 이번 틱에 생길 것
	for (const auto& [iTick, iIndex] : m_vecPending)
	{
		if (iTick > tCtx.Input.iTick)
			continue;
		SPAWN_HAZARD_ACTION tSpawn = m_tData.tSpawn;
		tSpawn.tSource.vOffset += m_tData.vSourceStep * static_cast<float>(iIndex);
		if (!m_tData.vecSourceHeights.empty())
			tSpawn.fSourceHeight = m_tData.vecSourceHeights[iIndex % m_tData.vecSourceHeights.size()];
		Execute_HazardSpawn(tSpawn, tCtx, 0);
	}
	std::erase_if(m_vecPending, [&tCtx](const auto& tPair) { return tPair.first <= tCtx.Input.iTick; });
}

CTetherTrialGimmick::CTetherTrialGimmick(const TETHER_TRIAL_DATA& tData, uint32_t iTickMs)
	: m_tData(tData)
	, m_iCycleTicks(Ms_To_Ticks(tData.iCycleMs, iTickMs))
	, m_iJudgeTicks(Ms_To_Ticks(tData.iJudgeMs, iTickMs))
	, m_iGroggyTicks(Ms_To_Ticks(tData.iGroggyMs, iTickMs))
{
}

void CTetherTrialGimmick::On_PatternSignal(BOSS_CONTEXT& tCtx, const std::string& strSignal)
{
	if (strSignal != m_tData.strSignal || m_isRunning)
		return;

	m_isRunning	= true;
	m_iCycle	= 0;
	m_vOrigin	= Get_TetherOrigin(m_tData, tCtx.Runtime.vPos);
	m_iLineMask	= static_cast<uint8_t>((1u << m_tData.vecLines.size()) - 1u);
	m_iAnchor	= 0xFF;
	Start_Cycle(tCtx);
}

void CTetherTrialGimmick::On_PatternEnded(BOSS_CONTEXT& tCtx)
{
	Finish(tCtx);
}

void CTetherTrialGimmick::Step(BOSS_CONTEXT& tCtx, bool bActive)
{
	if (m_isRunning == false)
		return;
	if (bActive == false)		// 사망 등 : 패턴이 끊겼으니 물체를 치움
	{
		Finish(tCtx);
		return;
	}

	Handle_Notices(tCtx);

	const uint32_t iNow = tCtx.Input.iTick;
	if (m_isJudged == false && iNow >= m_iCycleStartTick + m_iJudgeTicks)
	{
		Judge(tCtx);
		if (m_iLineMask == 0)
		{
			// 다 끊김 : 그로기 (패턴은 상태가 바뀌며 끊김)
			tCtx.vecOutEvents.push_back(LOG_EVENT{ "tether trial cleared, groggy" });
			tCtx.Runtime.iGroggyRequestTicks = (std::max)(m_iGroggyTicks, 1u);
			Finish(tCtx);
			return;
		}
		if (m_iCycle + 1 >= m_tData.iCycles)
		{
			tCtx.vecOutEvents.push_back(LOG_EVENT{ "tether trial failed, no groggy" });
			Finish(tCtx);
			return;
		}
	}

	if (m_isJudged && iNow >= m_iCycleStartTick + m_iCycleTicks)
	{
		++m_iCycle;
		Start_Cycle(tCtx);
	}
}

void CTetherTrialGimmick::Start_Cycle(BOSS_CONTEXT& tCtx)
{
	m_iCycleStartTick	= tCtx.Input.iTick;
	m_isJudged			= false;
	m_iBrokenMask		= 0;
	m_iTetherMask		= 0;
	m_iShieldMask		= 0;

	// 고정점 : 첫 회차는 방의 난수, 그다음은 차례로 (원작은 왼쪽 위 ↔ 오른쪽 위를 번갈음)
	const size_t iAnchors = m_tData.vecAnchors.size();
	m_iAnchor = (m_iAnchor == 0xFF)
		? static_cast<uint8_t>(std::uniform_int_distribution<size_t>(0, iAnchors - 1)(tCtx.Rng))
		: static_cast<uint8_t>((m_iAnchor + 1) % iAnchors);

	for (size_t i = 0; i < m_tData.vecPillars.size(); ++i)
	{
		PICKUP_SPAWN_REQUEST request{};
		request.strPresetId		= m_tData.strPillarPickup;
		request.vPos			= m_tData.vecPillars[i];
		request.iVisibleMask	= VISIBLE_ALL;		// 공유 : 누가 깨도 깨짐
		request.iTag			= TAG_PILLAR + static_cast<uint32_t>(i);
		tCtx.vecOutRequests.push_back(request);
	}
	tCtx.vecOutEvents.push_back(LOG_EVENT{ "tether cycle " + std::to_string(m_iCycle + 1) + " anchor " + std::to_string(m_iAnchor) });
	Push_State(tCtx);
}

void CTetherTrialGimmick::Handle_Notices(BOSS_CONTEXT& tCtx)
{
	if (tCtx.Input.pNotices == nullptr || m_isJudged)
		return;

	bool isChanged = false;
	for (const BOSS_NOTICE& notice : *tCtx.Input.pNotices)
	{
		const PICKUP_TAKEN_NOTICE* pTaken = std::get_if<PICKUP_TAKEN_NOTICE>(&notice);
		if (pTaken == nullptr)
			continue;

		if (pTaken->iTag == TAG_SHIELD)
		{
			m_iShieldMask = Get_JoinedMask(tCtx);	// 누가 주워도 모두
			isChanged = true;
			continue;
		}
		if (pTaken->iTag < TAG_PILLAR || pTaken->iTag >= TAG_PILLAR + m_tData.vecPillars.size())
			continue;

		const uint32_t iPillar = pTaken->iTag - TAG_PILLAR;
		m_iBrokenMask |= 1u << iPillar;
		isChanged = true;

		// 다 깸 : 마지막 기둥 자리에 쉴드 구슬, 플레이어마다 줄기
		if (m_iBrokenMask == (1ull << m_tData.vecPillars.size()) - 1ull)
		{
			PICKUP_SPAWN_REQUEST request{};
			request.strPresetId		= m_tData.strShieldPickup;
			request.vPos			= m_tData.vecPillars[iPillar];
			request.iVisibleMask	= VISIBLE_ALL;
			request.iTag			= TAG_SHIELD;
			tCtx.vecOutRequests.push_back(request);
			m_iTetherMask = Get_JoinedMask(tCtx);
		}
	}
	if (isChanged)
		Push_State(tCtx);
}

void CTetherTrialGimmick::Judge(BOSS_CONTEXT& tCtx)
{
	m_isJudged = true;
	const uint8_t	iJoined		= Get_JoinedMask(tCtx);
	const uint8_t	iKilled		= static_cast<uint8_t>(iJoined & ~m_iShieldMask);
	const VEC2		vAnchor		= m_tData.vecAnchors[m_iAnchor];

	// 판정 순간 줄기가 X 안을 지나는 보스 줄기가 끊김. 즉사한 플레이어의 줄기는 끊지 못함
	uint8_t iCut = 0;
	for (size_t iLine = 0; iLine < m_tData.vecLines.size(); ++iLine)
	{
		if ((m_iLineMask & (1u << iLine)) == 0)
			continue;
		const VEC2 vMark = Get_TetherMark(m_tData, m_vOrigin, iLine);
		for (uint8_t iSlot = 0; iSlot < MAX_PLAYERS; ++iSlot)
		{
			const uint8_t iBit = static_cast<uint8_t>(1u << iSlot);
			if ((m_iTetherMask & iJoined & ~iKilled & iBit) == 0)
				continue;
			const PLAYER_INPUT& tPlayer = (*tCtx.Input.pPlayers)[iSlot];
			if (Is_TetherTouchingMark(vAnchor, To_ScreenPlane(tPlayer.vFloorPos, tPlayer.fHeight), vMark, m_tData.fMarkRadius))
				iCut |= static_cast<uint8_t>(1u << iLine);
		}
	}
	m_iLineMask = static_cast<uint8_t>(m_iLineMask & ~iCut);

	tCtx.vecOutEvents.push_back(TETHER_JUDGED_EVENT{ iCut, iKilled });
	tCtx.vecOutEvents.push_back(LOG_EVENT{ "tether judged cut " + std::to_string(iCut) + " killed " + std::to_string(iKilled)
		+ " lines left " + std::to_string(m_iLineMask) });
	Clear_Cycle(tCtx);
	Push_State(tCtx);
}

void CTetherTrialGimmick::Clear_Cycle(BOSS_CONTEXT& tCtx)
{
	tCtx.vecOutRequests.push_back(PICKUP_CANCEL_REQUEST{ TAG_PILLAR, TAG_SHIELD });
	m_iTetherMask = 0;
	m_iShieldMask = 0;
}

void CTetherTrialGimmick::Finish(BOSS_CONTEXT& tCtx)
{
	if (m_isRunning == false)
		return;
	Clear_Cycle(tCtx);
	m_isRunning = false;
	m_iLineMask = 0;
	Push_State(tCtx);
}

void CTetherTrialGimmick::Push_State(BOSS_CONTEXT& tCtx) const
{
	TETHER_STATE_EVENT tEvent{};
	tEvent.isActive		= m_isRunning;
	tEvent.vOrigin		= m_vOrigin;
	tEvent.iLineMask	= m_iLineMask;
	tEvent.iAnchor		= m_iAnchor;
	tEvent.iTetherMask	= m_iTetherMask;
	tEvent.iShieldMask	= m_iShieldMask;
	tCtx.vecOutEvents.push_back(tEvent);
}

uint8_t CTetherTrialGimmick::Get_JoinedMask(const BOSS_CONTEXT& tCtx) const
{
	uint8_t iMask = 0;
	for (uint8_t i = 0; i < MAX_PLAYERS; ++i)
		if ((*tCtx.Input.pJoined)[i])
			iMask |= static_cast<uint8_t>(1u << i);
	return iMask;
}

NS_END
