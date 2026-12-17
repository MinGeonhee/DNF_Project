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

NS_END
