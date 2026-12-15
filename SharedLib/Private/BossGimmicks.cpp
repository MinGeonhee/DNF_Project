#include "pch.h"
#include "BossGimmicks.h"
#include "CTileGrid.h"

NS_BEGIN(Shared)

CPainGimmick::CPainGimmick(const PAIN_GIMMICK_DATA& tData, uint32_t iTickMs)
	: m_tData(tData)
	, m_iFirstDelayTicks(Ms_To_Ticks(tData.iFirstDelayMs, iTickMs))
	, m_iIntervalTicks(Ms_To_Ticks(tData.iIntervalMs, iTickMs))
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

	m_iNextDrainTick = tCtx.Input.iTick + m_iIntervalTicks;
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

NS_END
