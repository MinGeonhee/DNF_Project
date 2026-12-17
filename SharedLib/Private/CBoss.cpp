#include "pch.h"
#include "BossStates.h"
#include "BossGimmicks.h"
#include "CHazardTable.h"
#include "PickupData.h"
#include "CBoss.h"

NS_BEGIN(Shared)

CBoss::~CBoss() = default;

namespace
{
	bool IsDuplicate(const PATTERN_DATA& pattern, const std::vector<COMPILED_PATTERN>& compilled) {
		for (size_t i = 0; i < compilled.size(); ++i)
		{
			if (pattern.strID == compilled[i].strID)
				return true;
		}
		return false;
	}

	std::optional<std::string> Check_HazardData(const CHazardTable* pHazards, const std::vector<TIMELINE_ACTION>& actions)
	{
		for (size_t i = 0; i < actions.size(); ++i)
		{
			const SPAWN_HAZARD_ACTION* pAction = std::get_if<SPAWN_HAZARD_ACTION>(&actions[i].data);
			if (pAction == nullptr)
				continue;
			if (pHazards == nullptr || pHazards->Find(pAction->strPresetId) == nullptr)
				return " // index: " + std::to_string(i) + " // preset: " + pAction->strPresetId;
		}

		return std::nullopt;
	}
}

std::unique_ptr<CBoss> CBoss::Create(const BOSS_DATA& tData, const CConditionRegistry& tRegistry, const CHazardTable* pHazards, const CPickupTable* pPickups, uint32_t iTickMs, VEC2 vSpawnPos, std::string* pOutError)
{
	if (iTickMs == 0 || tData.fMaxHp <= 0.f || tData.iRepositionMinMs > tData.iRepositionMaxMs)
	{
		if (pOutError)
			*pOutError = "CBoss::Create Failed, data was invalid";
		return nullptr;
	}

	if (tData.vFootSize.fX <= 0.f || tData.vFootSize.fY <= 0.f
		|| tData.fWalkSpeed < 0.f || tData.fApproachDist < 0.f)
	{
		if (pOutError)
			*pOutError = "CBoss::Create Failed, movement data was invalid. boss id: " + tData.strId;
		return nullptr;
	}

	std::unique_ptr<CBoss> pBoss = std::unique_ptr<CBoss>(new CBoss);
	BOSS_RUNTIME& tRuntime = pBoss->m_tRuntime;

	// 패턴 시간표 변환 - 실행기가 가져갈 원본
	tRuntime.vecPatterns.reserve(tData.vecPatterns.size());
	tRuntime.vecEntryToPattern.reserve(tData.vecPatterns.size());
	for (const PATTERN_DATA& pattern : tData.vecPatterns)
	{
		std::optional<std::string> error = Check_HazardData(pHazards, pattern.vecActions);
		if (error != std::nullopt)
		{
			if (pOutError)
				*pOutError = "CBoss::Create Failed, hazard preset not found. boss id: " + tData.strId
				+ " // pattern id: " + pattern.strID + *error;

			return nullptr;
		}

		if (pattern.strID.empty())
		{
			if (pOutError)
				*pOutError = "CBoss::Create Failed, pattern id was invalid";
			return nullptr;
		}
		// 이미 변환된 것과 ID가 같으면 잘못된 데이터
		if (IsDuplicate(pattern, tRuntime.vecPatterns))
		{
			if (pOutError)
				*pOutError = "CBoss::Create Failed, duplicate pattern id: " + pattern.strID;
			return nullptr;
		}

		std::optional<COMPILED_PATTERN> compiled = Compile_Pattern(pattern, iTickMs, pOutError);
		if (compiled.has_value() == false)
		{
			if(pOutError)
				*pOutError =
					"CBoss::Create Failed, compile fail. boss id: "
					+ tData.strId
					+ " // pattern id: "
					+ pattern.strID + " // "
					+ *pOutError;
			return nullptr;
		}
		tRuntime.vecPatterns.push_back(std::move(*compiled));
	}

	// 선택 항목 - 시간표 인덱스 대응표
	for (size_t i = 0; i < tData.vecEntries.size(); ++i)
	{
		const PATTERN_ENTRY& entry = tData.vecEntries[i];
		bool bFind{ false };
		for (size_t j = 0; j < tData.vecPatterns.size(); ++j)
		{
			const PATTERN_DATA& pattern = tData.vecPatterns[j];
			if (pattern.strID == entry.strPatternID)
			{
				bFind = true;
				tRuntime.vecEntryToPattern.push_back(j);
				break;
			}
		}
		if (bFind == false)
		{
			if (pOutError)
				*pOutError
				= "CBoss::Create Failed, pattern of entry was not found. index: "
				+ std::to_string(i)
				+ " // id: "
				+ tData.vecEntries[i].strPatternID;
			return nullptr;
		}
	}

	// 선택기
	std::optional<CPatternSelector> selector = CPatternSelector::Create(tData.vecEntries, tRegistry, pOutError);
	if (selector.has_value() == false)
		return nullptr;
	tRuntime.Selector = std::move(*selector);

	// 수치
	tRuntime.iRepositionMinTicks = Ms_To_Ticks(tData.iRepositionMinMs, iTickMs);
	tRuntime.iRepositionMaxTicks = Ms_To_Ticks(tData.iRepositionMaxMs, iTickMs);
	tRuntime.iRecoverTicks = Ms_To_Ticks(tData.iRecoverMs, iTickMs);
	tRuntime.fHp = tData.fMaxHp;
	tRuntime.fMaxHp = tData.fMaxHp;
	tRuntime.vPos = vSpawnPos;
	tRuntime.fApproachDist = tData.fApproachDist;
	tRuntime.fWalkSpeed = tData.fWalkSpeed;
	tRuntime.vFootSize = tData.vFootSize;
	tRuntime.fTickSec = (float)(iTickMs) / 1000.f;
	tRuntime.iTickMs = iTickMs;

	// 기믹 부품
	if (tData.optPainGimmick.has_value())
	{
		const PAIN_GIMMICK_DATA& gimmick = *tData.optPainGimmick;
		if (gimmick.iIntervalMs == 0 || gimmick.iMaxGauge == 0
			|| gimmick.fScatterMin < 0.f || gimmick.fScatterMin > gimmick.fScatterMax)
		{
			if (pOutError)
				*pOutError = "CBoss::Create Failed, pain gimmick data was invalid. boss id: " + tData.strId;
			return nullptr;
		}
		if (pPickups == nullptr || pPickups->Find(gimmick.strOrbPresetId) == nullptr)
		{
			if (pOutError)
				*pOutError = "CBoss::Create Failed, pickup preset not found. boss id: " + tData.strId
				+ " // gimmick: " + CPainGimmick::GIMMICK_ID + " // preset: " + gimmick.strOrbPresetId;
			return nullptr;
		}
		pBoss->m_vecGimmicks.push_back(std::make_unique<CPainGimmick>(gimmick, iTickMs));
	}
	for (const AMBIENT_SPAWN_DATA& tAmbient : tData.vecAmbientSpawns)
	{
		const bool isPeriodic = tAmbient.vecOnPatternCategories.empty();
		if (pHazards == nullptr || pHazards->Find(tAmbient.tSpawn.strPresetId) == nullptr || (isPeriodic && tAmbient.iIntervalMinMs == 0) || tAmbient.iCount == 0)
		{
			if (pOutError)
				*pOutError = "CBoss::Create Failed, ambient spawn invalid. boss id: " + tData.strId + " // preset: " + tAmbient.tSpawn.strPresetId;
			return nullptr;
		}
		pBoss->m_vecGimmicks.push_back(std::make_unique<CAmbientSpawner>(tAmbient, iTickMs, tData.vecEntries));
	}
	if (tData.optTetherTrial.has_value())
	{
		const TETHER_TRIAL_DATA& tTether = *tData.optTetherTrial;
		if (pPickups == nullptr || pPickups->Find(tTether.strPillarPickup) == nullptr || pPickups->Find(tTether.strShieldPickup) == nullptr)
		{
			if (pOutError)
				*pOutError = "CBoss::Create Failed, tether trial pickup not found. boss id: " + tData.strId
				+ " // pillar: " + tTether.strPillarPickup + " // shield: " + tTether.strShieldPickup;
			return nullptr;
		}
		if (tTether.vecPillars.empty() || tTether.vecPillars.size() > CTetherTrialGimmick::MAX_PILLARS
			|| tTether.vecLines.empty() || tTether.vecLines.size() > TETHER_MAX_LINES || tTether.vecAnchors.empty()
			|| tTether.iCycles == 0 || tTether.iJudgeMs >= tTether.iCycleMs || tTether.strSignal.empty())
		{
			if (pOutError)
				*pOutError = "CBoss::Create Failed, tether trial data was invalid. boss id: " + tData.strId;
			return nullptr;
		}
		pBoss->m_vecGimmicks.push_back(std::make_unique<CTetherTrialGimmick>(tTether, iTickMs));
	}

	// 상태 목록
	std::unique_ptr<CCombatState> pCombat = std::make_unique<CCombatState>();
	pBoss->m_pCombat = pCombat.get();
	pBoss->m_StateMachine.Add_State(BOSS_STATE::Combat, std::move(pCombat));
	pBoss->m_StateMachine.Add_State(BOSS_STATE::Groggy, std::make_unique<CGroggyState>());
	pBoss->m_StateMachine.Add_State(BOSS_STATE::Dead, std::make_unique<CDeadState>());

	// 전환
	pBoss->m_StateMachine.Set_ChangeListener(
		[](BOSS_STATE ePrev, BOSS_STATE eNext, BOSS_CONTEXT& context) {
			context.vecOutEvents.push_back(BOSS_STATE_CHANGED_EVENT{ ePrev, eNext });
		});

	return pBoss;
}

void CBoss::Step(const BOSS_STEP_INPUT& tInput, std::mt19937& Rng, std::vector<ROOM_EVENT_DATA>& vecOutEvents, std::vector<BOSS_REQUEST>& vecOutRequests)
{
	BOSS_CONTEXT context{ m_tRuntime, tInput, Rng, vecOutEvents, vecOutRequests };

	if (m_StateMachine.Get_Current().has_value() == false)
		m_StateMachine.Start(BOSS_STATE::Combat, context);

	const size_t iEventsBefore = vecOutEvents.size();
	m_tRuntime.vecSignals.clear();
	m_StateMachine.Step(context);

	// 이번 Step 에 시작한 패턴을 기믹에 알림 (패턴 연동 장판 등)
	for (size_t i = iEventsBefore; i < vecOutEvents.size(); ++i)
	{
		if (std::holds_alternative<PATTERN_ENDED_EVENT>(vecOutEvents[i]))
			for (const std::unique_ptr<IBossGimmick>& pGimmick : m_vecGimmicks)
				pGimmick->On_PatternEnded(context);
		if (const PATTERN_STARTED_EVENT* pStarted = std::get_if<PATTERN_STARTED_EVENT>(&vecOutEvents[i]))
			for (const std::unique_ptr<IBossGimmick>& pGimmick : m_vecGimmicks)
				pGimmick->On_PatternStarted(context, pStarted->strPatternID);
	}
	// 시간표가 보낸 신호 (패턴 시작 알림 뒤라 같은 틱에 시작한 패턴의 신호도 기믹이 시작된 패턴을 알고 받는다)
	for (const std::string& strSignal : m_tRuntime.vecSignals)
		for (const std::unique_ptr<IBossGimmick>& pGimmick : m_vecGimmicks)
			pGimmick->On_PatternSignal(context, strSignal);

	// 기믹은 패턴과 별개로 돈다. 그로기·사망 중에는 결과만 받는다
	const bool bCombat = (m_StateMachine.Get_Current() == BOSS_STATE::Combat);
	for (const std::unique_ptr<IBossGimmick>& pGimmick : m_vecGimmicks)
		pGimmick->Step(context, bCombat);

	// 기믹이 그로기를 요청 (줄기를 다 끊음). 바깥 요청이라 다음 Step 맨 앞에서 바뀜. 사망이 먼저면 무시
	if (m_tRuntime.iGroggyRequestTicks > 0)
	{
		if (m_StateMachine.Get_Current() == BOSS_STATE::Combat && m_tRuntime.fHp > 0.f)
		{
			m_tRuntime.iGroggyTicks = m_tRuntime.iGroggyRequestTicks;
			m_StateMachine.Request_Change(BOSS_STATE::Groggy);
		}
		m_tRuntime.iGroggyRequestTicks = 0;
	}

	m_tRuntime.Mover.Step(m_tRuntime.vPos, m_tRuntime.vFootSize, m_tRuntime.fTickSec, tInput);
}

void CBoss::Apply_Damage(float fDamage)
{
	if (fDamage <= 0.f || m_tRuntime.fHp <= 0.f)
		return;

	m_tRuntime.fHp = (std::max)(0.f, m_tRuntime.fHp - fDamage);
	if (m_tRuntime.fHp <= 0.f)
		m_StateMachine.Request_Change(BOSS_STATE::Dead);    // 바깥 요청은 다음 Step 맨 앞에서 처리 (BOSS_STATE_CHANGED 이벤트)
}

std::optional<COMBAT_STATE> CBoss::Get_CombatState() const
{
	if (m_pCombat == nullptr)
		return std::nullopt;
	return m_pCombat->Get_Current();
}


NS_END