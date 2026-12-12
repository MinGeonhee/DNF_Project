#include "pch.h"
#include "CBossSimState.h"

USING(Tool)

namespace
{
	// [임시] 테스트용 조건. SharedLib에 표준 조건 등록 함수가 생기면 그것으로 바꾼다 (작업 문서 "SharedLib 요청").
	// 경계는 "이하/이상"으로 둔다: HP 50% 패턴은 정확히 50%에서도 나와야 한다
	bool Condition_HpBelow(const Shared::SELECT_CONTEXT& tContext, float fParam)	{ return tContext.fHPRatio <= fParam; }
	bool Condition_HpAbove(const Shared::SELECT_CONTEXT& tContext, float fParam)	{ return tContext.fHPRatio > fParam; }
	bool Condition_Near(const Shared::SELECT_CONTEXT& tContext, float fParam)		{ return tContext.fNearestPlayerDist <= fParam; }
	bool Condition_Far(const Shared::SELECT_CONTEXT& tContext, float fParam)		{ return tContext.fNearestPlayerDist >= fParam; }

	Shared::PATTERN_ENTRY Make_Entry(const char* pID, Shared::PATTERN_CATEGORY eCategory, uint32 iWeight)
	{
		Shared::PATTERN_ENTRY tEntry;
		tEntry.strPatternID = pID;
		tEntry.eCategory = eCategory;
		tEntry.iWeight = iWeight;
		return tEntry;
	}

	// 작업 문서 "기본 테스트 항목" 표
	std::vector<Shared::PATTERN_ENTRY> Make_DefaultEntries()
	{
		using Shared::PATTERN_CATEGORY;
		std::vector<Shared::PATTERN_ENTRY> vecEntries;
		vecEntries.push_back(Make_Entry("P1", PATTERN_CATEGORY::Strong, 2));
		vecEntries.push_back(Make_Entry("P3", PATTERN_CATEGORY::Strong, 1));
		vecEntries.push_back(Make_Entry("P5", PATTERN_CATEGORY::Medium, 1));
		vecEntries.push_back(Make_Entry("P6", PATTERN_CATEGORY::Medium, 1));

		Shared::PATTERN_ENTRY tCharge = Make_Entry("P7", PATTERN_CATEGORY::Weak, 1);		// 돌진
		tCharge.vecRequires.push_back({ "Far", 300.f });
		vecEntries.push_back(tCharge);

		Shared::PATTERN_ENTRY tMelee = Make_Entry("P12", PATTERN_CATEGORY::Weak, 2);		// 평타
		tMelee.vecRequires.push_back({ "Near", 200.f });
		vecEntries.push_back(tMelee);

		Shared::PATTERN_ENTRY tHp50 = Make_Entry("P9", PATTERN_CATEGORY::Strong, 1);		// HP 50%
		tHp50.trigger = Shared::CONDITION_REF{ "HpBelow", 0.5f };
		tHp50.isOnce = true;
		tHp50.iPriority = 2;
		vecEntries.push_back(tHp50);

		Shared::PATTERN_ENTRY tHp30 = Make_Entry("P10", PATTERN_CATEGORY::Strong, 1);		// HP 30%
		tHp30.trigger = Shared::CONDITION_REF{ "HpBelow", 0.3f };
		tHp30.isOnce = true;
		tHp30.iPriority = 1;
		vecEntries.push_back(tHp30);

		return vecEntries;
	}

	// [임시] 2단계에서 편집하지 않은 패턴 ID용 시간표 (보스는 선택 항목 ID마다 시간표가 있어야 생성된다)
	Shared::PATTERN_DATA Make_PlaceholderTimeline(const std::string& strID)
	{
		Shared::PATTERN_DATA tData;
		tData.strID = strID;
		tData.iLengthMs = 1000;
		tData.vecActions.push_back({ 0, Shared::LOG_ACTION{ strID + " 시작" } });
		tData.vecActions.push_back({ 500, Shared::LOG_ACTION{ strID + " 타격" } });
		return tData;
	}

	// 작업 문서 확인 목록 5번: 순서를 일부러 섞어 입력 (정렬·같은 시각 순서 유지 확인용)
	Shared::PATTERN_DATA Make_DefaultTimeline()
	{
		Shared::PATTERN_DATA tData;
		tData.strID = "P1";
		tData.iLengthMs = 600;
		tData.vecActions.push_back({ 400, Shared::LOG_ACTION{ "400ms" } });
		tData.vecActions.push_back({ 0, Shared::LOG_ACTION{ "0ms" } });
		tData.vecActions.push_back({ 100, Shared::LOG_ACTION{ "100ms 첫째" } });
		tData.vecActions.push_back({ 100, Shared::LOG_ACTION{ "100ms 둘째" } });
		return tData;
	}

	// std::visit용: 람다 여러 개를 오버로드 하나로 묶는다
	template<typename... Ts>
	struct OVERLOADED : Ts... { using Ts::operator()...; };

	// 액션 종류마다 표시 문자열. 나머지를 전부 받는 람다를 두지 않는다:
	// ACTION_DATA에 종류가 늘면 여기서 컴파일 오류가 나 빠뜨리지 않게
	std::string Describe_Action(const Shared::ACTION_DATA& tData)
	{
		return std::visit(OVERLOADED{
			[](const Shared::LOG_ACTION& tLog) -> std::string { return tLog.strText; },
		}, tData);
	}

	// 방 이벤트 종류마다 표시 문자열. 위와 같이 나머지를 받는 람다를 두지 않는다
	std::string Describe_RoomEvent(const Shared::ROOM_EVENT_DATA& tData)
	{
		return std::visit(OVERLOADED{
			[](const Shared::PLAYER_JOINED_EVENT& tEvent) -> std::string { return "PlayerJoined " + std::to_string(tEvent.iSlot); },
			[](const Shared::PLAYER_LEFT_EVENT& tEvent) -> std::string { return "PlayerLeft " + std::to_string(tEvent.iSlot); },
			[](const Shared::LOG_EVENT& tEvent) -> std::string { return "Log " + tEvent.strText; },
			[](const Shared::PATTERN_STARTED_EVENT& tEvent) -> std::string { return "PatternStarted " + tEvent.strPatternID; },
			[](const Shared::PATTERN_ENDED_EVENT& tEvent) -> std::string { return "PatternEnded " + tEvent.strPatternID; },
			[](const Shared::BOSS_STATE_CHANGED_EVENT& tEvent) -> std::string {
				return std::string("BossState ") + Get_BossStateName(tEvent.ePrev) + " → " + Get_BossStateName(tEvent.eNext);
			},
		}, tData);
	}
}

void CBossSimState::Initialize(const Shared::CTileGrid* pGrid)
{
	m_pGrid = pGrid;

	m_tRegistry.Register("HpBelow", &Condition_HpBelow);
	m_tRegistry.Register("HpAbove", &Condition_HpAbove);
	m_tRegistry.Register("Near", &Condition_Near);
	m_tRegistry.Register("Far", &Condition_Far);

	Restore_DefaultEntries();
	Rebuild_Selector();

	Restore_DefaultTimeline();
	Compile_Timeline();

	Create_Room();
}

void CBossSimState::Modify_EditEntries(const std::function<void(std::vector<Shared::PATTERN_ENTRY>&)>& fnModify)
{
	fnModify(m_vecEditEntries);
	m_bEditDirty = true;
}

void CBossSimState::Restore_DefaultEntries()
{
	m_vecEditEntries = Make_DefaultEntries();
	m_bEditDirty = true;
}

bool CBossSimState::Rebuild_Selector()
{
	m_bEditDirty = false;
	Clear_Stats();
	m_tRng.seed(m_iSeed);

	if (!Recreate_Selector(m_vecEditEntries))
	{
		m_vecBuiltEntries.clear();
		return false;
	}

	m_vecBuiltEntries = m_vecEditEntries;
	m_tStats.vecEntryCounts.assign(m_vecBuiltEntries.size(), 0);
	return true;
}

bool CBossSimState::Recreate_Selector(const std::vector<Shared::PATTERN_ENTRY>& vecEntries)
{
	m_strBuildError.clear();
	m_optSelector = Shared::CPatternSelector::Create(vecEntries, m_tRegistry, &m_strBuildError);
	return m_optSelector.has_value();
}

void CBossSimState::Run_Select(uint32 iCount)
{
	if (!m_optSelector.has_value())
		return;

	for (uint32 i = 0; i < iCount; ++i)
		Record_Select(m_optSelector->Select(m_tContext, m_tRng));
}

void CBossSimState::Reset_AndRun(uint32 iCount)
{
	if (!Recreate_Selector(m_vecBuiltEntries))
		return;

	Clear_Stats();
	m_tStats.vecEntryCounts.assign(m_vecBuiltEntries.size(), 0);
	m_tRng.seed(m_iSeed);
	Run_Select(iCount);
}

void CBossSimState::Clear_Stats()
{
	m_tStats = BOSS_SELECT_STATS{};
}

void CBossSimState::Record_Select(const std::optional<size_t>& optIndex)
{
	++m_tStats.iTotalRuns;

	m_tStats.deqRecent.push_back(optIndex);
	if (m_tStats.deqRecent.size() > BOSS_SELECT_STATS::RECENT_MAX)
		m_tStats.deqRecent.pop_front();

	if (!optIndex.has_value() || *optIndex >= m_vecBuiltEntries.size())
	{
		++m_tStats.iFailCount;
		return;
	}

	const Shared::PATTERN_CATEGORY eCategory = m_vecBuiltEntries[*optIndex].eCategory;
	++m_tStats.vecEntryCounts[*optIndex];
	if (static_cast<size_t>(eCategory) < BOSS_SELECT_STATS::CATEGORY_COUNT)
		++m_tStats.arrCategoryCounts[static_cast<size_t>(eCategory)];

	if (m_tStats.optLastCategory == eCategory)
		++m_tStats.iSameCategoryCount;
	m_tStats.optLastCategory = eCategory;
}

uint32 CBossSimState::Count_OnceRepeated() const
{
	uint32 iCount = 0;
	for (size_t i = 0; i < m_vecBuiltEntries.size() && i < m_tStats.vecEntryCounts.size(); ++i)
	{
		if (m_vecBuiltEntries[i].isOnce && m_tStats.vecEntryCounts[i] >= 2)
			++iCount;
	}
	return iCount;
}

// ---- 2단계: 타임라인 ----

void CBossSimState::Modify_EditTimeline(const std::function<void(Shared::PATTERN_DATA&)>& fnModify)
{
	fnModify(m_tEditTimeline);
	m_bTimelineDirty = true;
}

void CBossSimState::Restore_DefaultTimeline()
{
	m_tEditTimeline = Make_DefaultTimeline();
	m_bTimelineDirty = true;
}

void CBossSimState::Set_TickMs(uint32 iTickMs)
{
	if (iTickMs == m_iTickMs)
		return;
	m_iTickMs = iTickMs;
	m_bTimelineDirty = true;
}

bool CBossSimState::Compile_Timeline()
{
	// 실행기가 이전 변환 결과를 가리키고 있으므로 바꾸기 전에 멈춘다
	Rewind_Timeline();
	m_bTimelineDirty = false;

	m_strCompileError.clear();
	m_optCompiled = Shared::Compile_Pattern(m_tEditTimeline, m_iTickMs, &m_strCompileError);
	if (m_optCompiled.has_value())
		m_optCompiledSource = m_tEditTimeline;
	else
		m_optCompiledSource.reset();
	return m_optCompiled.has_value();
}

void CBossSimState::Start_Timeline()
{
	if (!m_optCompiled.has_value())
		return;

	m_vecTimelineLog.clear();
	m_fTimelineAcc = 0.f;
	m_iTimelineStartTick = m_iTimelineNowTick;
	m_tRunner.Start(&*m_optCompiled, m_iTimelineNowTick);
	Pop_TimelineActions();
}

void CBossSimState::Step_Timeline()
{
	if (!m_tRunner.Is_Running())
		return;

	++m_iTimelineNowTick;
	Pop_TimelineActions();
}

void CBossSimState::Rewind_Timeline()
{
	m_tRunner.Stop();
	m_bTimelinePlaying = false;
	m_fTimelineAcc = 0.f;
	m_iTimelineNowTick = 0;
	m_iTimelineStartTick = 0;
	m_vecTimelineLog.clear();
}

void CBossSimState::Set_TimelinePlaying(bool bPlaying)
{
	// 시작하지 않았거나 이미 끝났으면 처음부터 시작해서 재생한다
	if (bPlaying && (!m_tRunner.Is_Running() || Is_TimelineFinished()))
		Start_Timeline();

	m_bTimelinePlaying = bPlaying && m_tRunner.Is_Running();
	m_fTimelineAcc = 0.f;
}

void CBossSimState::Update_Timeline(float fTimeDelta)
{
	if (!m_bTimelinePlaying || 0 == m_iTickMs)
		return;

	const float fTickSec = static_cast<float>(m_iTickMs) / 1000.f;
	m_fTimelineAcc += fTimeDelta;
	while (m_fTimelineAcc >= fTickSec && m_bTimelinePlaying)
	{
		m_fTimelineAcc -= fTickSec;
		Step_Timeline();
		if (Is_TimelineFinished())
			m_bTimelinePlaying = false;
	}
}

void CBossSimState::Pop_TimelineActions()
{
	std::vector<const Shared::ACTION_DATA*> vecPopped;
	m_tRunner.Advance(m_iTimelineNowTick, vecPopped);

	const uint32 iElapsed = Get_TimelineElapsed();
	for (const Shared::ACTION_DATA* pData : vecPopped)
		m_vecTimelineLog.push_back(BOSS_TIMELINE_LOG{ iElapsed, Describe_Action(*pData) });
}

// ---- 3단계: 방 이벤트 로그 ----

bool CBossSimState::Create_Room()
{
	m_bRoomPlaying = false;
	m_fRoomAcc = 0.f;
	m_arrSlotJoined.fill(false);
	m_vecRoomLog.clear();
	// 방이 보스를 들고 있으므로 방을 바꾸면 보스 관련 기록도 버린다
	m_pBossForHp = nullptr;
	m_strBossError.clear();
	Clear_BossTracking();

	Shared::ROOM_DESC tDesc{};
	tDesc.iTickMs = m_iRoomTickMs;
	tDesc.iSeed = m_iRoomSeed;
	tDesc.pGrid = m_pGrid;

	m_strRoomError.clear();
	m_pRoom = Shared::CRoom::Create(tDesc, &m_strRoomError);
	return nullptr != m_pRoom;
}

void CBossSimState::Join_RoomPlayer(uint8 iSlot)
{
	if (!m_pRoom)
		return;
	m_pRoom->Join_Player(iSlot);
	Apply_PlayerInput(iSlot);		// 방은 참가 중인 슬롯의 입력만 받는다
	Drain_RoomEvents();
}

void CBossSimState::Leave_RoomPlayer(uint8 iSlot)
{
	if (!m_pRoom)
		return;
	m_pRoom->Leave_Player(iSlot);
	Drain_RoomEvents();
}

void CBossSimState::Step_Room()
{
	if (!m_pRoom)
		return;
	m_pRoom->Step();
	Drain_RoomEvents();
}

void CBossSimState::Update_Room(float fTimeDelta)
{
	if (!m_bRoomPlaying || !m_pRoom || 0 == m_iRoomTickMs)
		return;

	// 재생 간격은 방을 만들 때의 틱 길이 (입력칸은 "방 만들기" 전까지 반영되지 않는다)
	const float fTickSec = static_cast<float>(m_pRoom->Get_TickMs()) / 1000.f;
	m_fRoomAcc += fTimeDelta;
	while (m_fRoomAcc >= fTickSec)
	{
		m_fRoomAcc -= fTickSec;
		Step_Room();
	}
}

void CBossSimState::Drain_RoomEvents()
{
	// Drain_Events는 넘긴 버퍼와 바꿔치기한 뒤 방 쪽을 비운다. 넘기는 버퍼는 비어 있어야 한다
	m_vecDrainBuffer.clear();
	m_pRoom->Drain_Events(m_vecDrainBuffer);

	for (const Shared::ROOM_EVENT& tEvent : m_vecDrainBuffer)
	{
		// 슬롯 표시용 기록 (방이 참가 여부를 공개하지 않는다)
		if (const Shared::PLAYER_JOINED_EVENT* pJoined = std::get_if<Shared::PLAYER_JOINED_EVENT>(&tEvent.data))
		{
			if (pJoined->iSlot < Shared::MAX_PLAYERS)
				m_arrSlotJoined[pJoined->iSlot] = true;
		}
		else if (const Shared::PLAYER_LEFT_EVENT* pLeft = std::get_if<Shared::PLAYER_LEFT_EVENT>(&tEvent.data))
		{
			if (pLeft->iSlot < Shared::MAX_PLAYERS)
				m_arrSlotJoined[pLeft->iSlot] = false;
		}
		// 보스 진행 표시용 기록 (CBoss가 현재 패턴·시작 틱을 공개하지 않는다)
		else if (const Shared::PATTERN_STARTED_EVENT* pStarted = std::get_if<Shared::PATTERN_STARTED_EVENT>(&tEvent.data))
		{
			m_optCurrentPattern = pStarted->strPatternID;
			m_iPatternStartTick = tEvent.iTick;
		}
		else if (std::holds_alternative<Shared::PATTERN_ENDED_EVENT>(tEvent.data))
		{
			m_optCurrentPattern.reset();
			m_iRepositionStartTick = tEvent.iTick;
		}

		m_vecRoomLog.push_back(BOSS_ROOM_LOG{ tEvent.iTick, Describe_RoomEvent(tEvent.data) });
	}
}

// ---- 4단계: 보스 ----

const char* Tool::Get_BossStateName(Shared::BOSS_STATE eState)
{
	switch (eState)
	{
	case Shared::BOSS_STATE::Combat:	return "Combat";
	case Shared::BOSS_STATE::Groggy:	return "Groggy";
	case Shared::BOSS_STATE::Dead:		return "Dead";
	default:							return "?";
	}
}

const char* Tool::Get_CombatStateName(Shared::COMBAT_STATE eState)
{
	switch (eState)
	{
	case Shared::COMBAT_STATE::Reposition:	return "Reposition";
	case Shared::COMBAT_STATE::Execute:		return "Execute";
	default:								return "?";
	}
}

bool CBossSimState::Build_BossData(Shared::BOSS_DATA& tOut)
{
	if (m_vecBuiltEntries.empty())
	{
		m_strBossError = "선택기가 없다 (보스 검사 창에서 선택기 다시 만들기)";
		return false;
	}

	tOut = Shared::BOSS_DATA{};
	tOut.strId = "TestBoss";
	tOut.fMaxHp = m_tBossDesc.fMaxHp;
	tOut.iRepositionMinMs = m_tBossDesc.iRepositionMinMs;
	tOut.iRepositionMaxMs = m_tBossDesc.iRepositionMaxMs;
	tOut.vecEntries = m_vecBuiltEntries;

	// 시간표: 2단계에서 변환한 것 + 나머지 항목 ID는 [임시]
	m_vecPlaceholderIDs.clear();
	if (m_optCompiledSource.has_value())
		tOut.vecPatterns.push_back(*m_optCompiledSource);

	for (const Shared::PATTERN_ENTRY& tEntry : tOut.vecEntries)
	{
		const bool bHasPattern = std::any_of(tOut.vecPatterns.begin(), tOut.vecPatterns.end(),
			[&tEntry](const Shared::PATTERN_DATA& tPattern) { return tPattern.strID == tEntry.strPatternID; });
		if (bHasPattern)
			continue;

		tOut.vecPatterns.push_back(Make_PlaceholderTimeline(tEntry.strPatternID));
		m_vecPlaceholderIDs.push_back(tEntry.strPatternID);
	}
	return true;
}

bool CBossSimState::Spawn_Boss()
{
	m_strBossError.clear();
	if (!m_pRoom)
	{
		m_strBossError = "방이 없다";
		return false;
	}
	if (m_pRoom->Get_Boss())
	{
		m_strBossError = "방에 이미 보스가 있다 (방 다시 만들고 소환)";
		return false;
	}

	Shared::BOSS_DATA tData;
	if (!Build_BossData(tData))
		return false;

	std::unique_ptr<Shared::CBoss> pBoss = Shared::CBoss::Create(tData, m_tRegistry, m_pRoom->Get_TickMs(), m_tBossDesc.vSpawnPos, &m_strBossError);
	if (!pBoss)
		return false;

	Shared::CBoss* pRaw = pBoss.get();
	if (!m_pRoom->Spawn_Boss(std::move(pBoss)))
	{
		m_strBossError = "CRoom::Spawn_Boss 실패";
		return false;
	}

	m_pBossForHp = pRaw;
	m_fSpawnedMaxHp = tData.fMaxHp;
	Clear_BossTracking();
	m_iRepositionStartTick = m_pRoom->Get_Tick();	// 첫 Step에서 Reposition으로 시작한다
	return true;
}

bool CBossSimState::Respawn_Boss()
{
	const std::array<bool, Shared::MAX_PLAYERS> arrWasJoined = m_arrSlotJoined;
	if (!Create_Room())
		return false;

	for (uint8 iSlot = 0; iSlot < Shared::MAX_PLAYERS; ++iSlot)
	{
		if (arrWasJoined[iSlot])
			Join_RoomPlayer(iSlot);
	}
	return Spawn_Boss();
}

void CBossSimState::Set_BossHpRatio(float fRatio)
{
	if (!m_pBossForHp || !Has_Boss())
		return;
	m_pBossForHp->Set_Hp(std::clamp(fRatio, 0.f, 1.f) * m_fSpawnedMaxHp);
}

void CBossSimState::Set_PlayerPos(uint8 iSlot, Shared::VEC2 vPos)
{
	if (iSlot >= Shared::MAX_PLAYERS)
		return;
	m_arrPlayerPos[iSlot] = vPos;
	Apply_PlayerInput(iSlot);
}

void CBossSimState::Apply_PlayerInput(uint8 iSlot)
{
	if (!m_pRoom || iSlot >= Shared::MAX_PLAYERS)
		return;

	Shared::PLAYER_INPUT tInput{};
	tInput.vFloorPos = m_arrPlayerPos[iSlot];
	m_pRoom->Set_PlayerInput(iSlot, tInput);
}

void CBossSimState::Clear_BossTracking()
{
	m_optCurrentPattern.reset();
	m_iPatternStartTick = 0;
	m_iRepositionStartTick = 0;
}

uint32 CBossSimState::Elapsed_Since(uint32 iStartTick) const
{
	// 방 Step은 보스 Step 뒤에 틱을 올리므로 마지막 보스 Step의 틱 = 방 틱 - 1
	const uint32 iRoomTick = Get_RoomTick();
	if (0 == iRoomTick || iRoomTick - 1 < iStartTick)
		return 0;
	return iRoomTick - 1 - iStartTick;
}
