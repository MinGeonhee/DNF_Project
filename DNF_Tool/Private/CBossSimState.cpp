#include "pch.h"
#include "CBossSimState.h"
#include "Conditions.h"

USING(Tool)

namespace
{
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

	// 이동 예시 시간표 (작업 문서 5단계 "이동 예시 시간표" 표). 단일 패턴 검사 모드로 바로 확인하는 용도
	Shared::TIMELINE_ACTION Make_Teleport(uint32 iTimeMs, Shared::MOVE_ANCHOR eAnchor, Shared::VEC2 vOffset)
	{
		return { iTimeMs, Shared::TELEPORT_ACTION{ Shared::MOVE_TARGET{ eAnchor, vOffset } } };
	}

	Shared::TIMELINE_ACTION Make_Chase(uint32 iTimeMs, float fSpeed, float fStopDist, uint32 iDurationMs)
	{
		return { iTimeMs, Shared::CHASE_ACTION{ fSpeed, fStopDist, iDurationMs } };
	}

	// 장판 예시 시간표 (tool-hazard 4단계). 프리셋 ID는 테스트 프리셋 (circle·line·sector)
	Shared::TIMELINE_ACTION Make_SpawnHazard(uint32 iTimeMs, const char* pPresetId, Shared::MOVE_ANCHOR ePos, Shared::MOVE_ANCHOR eTarget)
	{
		Shared::SPAWN_HAZARD_ACTION tSpawn{};
		tSpawn.strPresetId = pPresetId;
		tSpawn.tPos = Shared::MOVE_TARGET{ ePos, {} };
		tSpawn.tTarget = Shared::MOVE_TARGET{ eTarget, {} };
		return { iTimeMs, tSpawn };
	}

	// 추적 장판 예시 (tool-hazard 5단계). 출발점은 보스(Self) + 오프셋, 높이 0이면 마름모 없음
	Shared::TIMELINE_ACTION Make_TrackHazard(uint32 iTimeMs, const char* pPresetId, Shared::HAZARD_TRACK eTrack,
		Shared::VEC2 vSourceOffset, float fSourceHeight)
	{
		Shared::SPAWN_HAZARD_ACTION tSpawn{};
		tSpawn.strPresetId = pPresetId;
		tSpawn.tPos = Shared::MOVE_TARGET{ Shared::MOVE_ANCHOR::Self, {} };
		tSpawn.tTarget = Shared::MOVE_TARGET{ Shared::MOVE_ANCHOR::Self, {} };
		tSpawn.eTrack = eTrack;
		tSpawn.tSource = Shared::MOVE_TARGET{ Shared::MOVE_ANCHOR::Self, vSourceOffset };
		tSpawn.fSourceHeight = fSourceHeight;
		return { iTimeMs, tSpawn };
	}

	// HZ_DIAMOND6: 6발, 출발점을 보스 둘레(반지름 60, 위쪽 반원 쪽부터)에 고르게
	Shared::PATTERN_DATA Make_Diamond6()
	{
		Shared::PATTERN_DATA tData{ "HZ_DIAMOND6", 3500, {} };
		constexpr int32 SHOT_COUNT = 6;
		for (int32 i = 0; i < SHOT_COUNT; ++i)
		{
			const float fAngle = 2.f * Shared::PI * static_cast<float>(i) / static_cast<float>(SHOT_COUNT) - 0.5f * Shared::PI;
			const Shared::VEC2 vOffset{ cosf(fAngle) * 60.f, sinf(fAngle) * 60.f };
			tData.vecActions.push_back(Make_TrackHazard(static_cast<uint32>(i) * 200, "track", Shared::HAZARD_TRACK::Player, vOffset, 120.f));
		}
		return tData;
	}

	struct TIMELINE_EXAMPLE
	{
		const char*	pName;
		Shared::PATTERN_DATA (*fnMake)();
	};

	constexpr TIMELINE_EXAMPLE TIMELINE_EXAMPLES[] = {
		{ "MV_CENTER", [] { return Shared::PATTERN_DATA{ "MV_CENTER", 600, { Make_Teleport(0, Shared::MOVE_ANCHOR::MapCenter, { 0.f, 0.f }) } }; } },
		{ "MV_WALL", [] { return Shared::PATTERN_DATA{ "MV_WALL", 600, { Make_Teleport(0, Shared::MOVE_ANCHOR::World, { 660.f, 150.f }) } }; } },	// 세로 벽 안
		{ "MV_NEAR", [] { return Shared::PATTERN_DATA{ "MV_NEAR", 600, { Make_Teleport(0, Shared::MOVE_ANCHOR::NearestPlayer, { 100.f, 0.f }) } }; } },
		{ "MV_SIDE", [] { return Shared::PATTERN_DATA{ "MV_SIDE", 600, { Make_Teleport(0, Shared::MOVE_ANCHOR::MapRandomSide, { 50.f, 0.f }) } }; } },
		{ "MV_CHASE_1S", [] { return Shared::PATTERN_DATA{ "MV_CHASE_1S", 2000, { Make_Chase(0, 300.f, 0.f, 1000) } }; } },
		{ "MV_CHASE_ALL", [] { return Shared::PATTERN_DATA{ "MV_CHASE_ALL", 2000, { Make_Chase(0, 300.f, 0.f, 0) } }; } },
		{ "MV_MOVETO", [] {
			return Shared::PATTERN_DATA{ "MV_MOVETO", 3000,
				{ { 0, Shared::MOVE_TO_ACTION{ Shared::MOVE_TARGET{ Shared::MOVE_ANCHOR::MapCenter, { 0.f, 0.f } }, 200.f, 0 } } } };
		} },
		{ "MV_STOP", [] {
			return Shared::PATTERN_DATA{ "MV_STOP", 2000, { Make_Chase(0, 300.f, 0.f, 0), { 500, Shared::STOP_MOVE_ACTION{} } } };
		} },
		{ "HZ_CIRCLE", [] {
			return Shared::PATTERN_DATA{ "HZ_CIRCLE", 1500, { Make_SpawnHazard(0, "circle", Shared::MOVE_ANCHOR::Self, Shared::MOVE_ANCHOR::Self) } };
		} },
		{ "HZ_LINE", [] {
			return Shared::PATTERN_DATA{ "HZ_LINE", 1500, { Make_SpawnHazard(0, "line", Shared::MOVE_ANCHOR::Self, Shared::MOVE_ANCHOR::NearestPlayer) } };
		} },
		{ "HZ_SECTOR", [] {
			return Shared::PATTERN_DATA{ "HZ_SECTOR", 1500, { Make_SpawnHazard(0, "sector", Shared::MOVE_ANCHOR::Self, Shared::MOVE_ANCHOR::NearestPlayer) } };
		} },
		{ "HZ_MULTI", [] {
			return Shared::PATTERN_DATA{ "HZ_MULTI", 2000, {
				Make_SpawnHazard(0, "circle", Shared::MOVE_ANCHOR::NearestPlayer, Shared::MOVE_ANCHOR::NearestPlayer),
				Make_SpawnHazard(300, "circle", Shared::MOVE_ANCHOR::NearestPlayer, Shared::MOVE_ANCHOR::NearestPlayer),
				Make_SpawnHazard(600, "circle", Shared::MOVE_ANCHOR::NearestPlayer, Shared::MOVE_ANCHOR::NearestPlayer) } };
		} },
		{ "HZ_TRACK_PLAYER", [] {
			return Shared::PATTERN_DATA{ "HZ_TRACK_PLAYER", 2500,
				{ Make_TrackHazard(0, "track", Shared::HAZARD_TRACK::Player, Shared::VEC2{ 0.f, -60.f }, 120.f) } };
		} },
		{ "HZ_TRACK_BOSS", [] {
			return Shared::PATTERN_DATA{ "HZ_TRACK_BOSS", 2500,
				{ Make_TrackHazard(0, "track_big", Shared::HAZARD_TRACK::Boss, Shared::VEC2{}, 0.f) } };
		} },
		{ "HZ_DIAMOND6", [] { return Make_Diamond6(); } },
	};

	std::string Format_Vec2(const Shared::VEC2& vValue)
	{
		char szText[64]{};
		sprintf_s(szText, "(%.1f, %.1f)", vValue.fX, vValue.fY);
		return szText;
	}

	std::string Describe_Target(const Shared::MOVE_TARGET& tTarget)
	{
		char szText[96]{};
		sprintf_s(szText, "%s (%.0f, %.0f)", Get_MoveAnchorName(tTarget.eAnchor), tTarget.vOffset.fX, tTarget.vOffset.fY);
		return szText;
	}

	// tool-hazard 2단계 테스트 프리셋: 종류마다 하나 (경고 1000ms, 활성 0 = 한 틱 폭발). ID는 그리기 쪽 비주얼 이름으로도 쓴다
	std::vector<Shared::HAZARD_PRESET> Make_DefaultHazardPresets()
	{
		auto fnMake = [](const char* pID, Shared::HAZARD_KIND eKind)
		{
			Shared::HAZARD_PRESET tPreset{};
			tPreset.strId = pID;
			tPreset.eKind = eKind;
			tPreset.iWarnMs = 1000;
			tPreset.iActiveMs = 0;
			tPreset.strVisualId = pID;
			return tPreset;
		};

		std::vector<Shared::HAZARD_PRESET> vecPresets;
		Shared::HAZARD_PRESET tCircle = fnMake("circle", Shared::HAZARD_KIND::Circle);
		tCircle.fRadius = 100.f;
		vecPresets.push_back(tCircle);

		Shared::HAZARD_PRESET tRing = fnMake("ring", Shared::HAZARD_KIND::Ring);
		tRing.fRadius = 100.f;
		tRing.fInnerRadius = 40.f;
		vecPresets.push_back(tRing);

		Shared::HAZARD_PRESET tBox = fnMake("box", Shared::HAZARD_KIND::Box);
		tBox.vHalfSize = Shared::VEC2{ 100.f, 50.f };
		vecPresets.push_back(tBox);

		Shared::HAZARD_PRESET tLine = fnMake("line", Shared::HAZARD_KIND::Line);
		tLine.fHalfWidth = 20.f;
		vecPresets.push_back(tLine);

		Shared::HAZARD_PRESET tSector = fnMake("sector", Shared::HAZARD_KIND::Sector);
		tSector.fRadius = 100.f;
		tSector.fHalfAngleDeg = 30.f;	// [임시] 테스트 그림 base_warning_sector가 반각 약 30도 (눌림을 편 값)
		vecPresets.push_back(tSector);

		// 5단계 추적 원: 1초 따라가다 고정, 2초에 터짐 (작업 문서 HZ_TRACK_PLAYER)
		Shared::HAZARD_PRESET tTrack = fnMake("track", Shared::HAZARD_KIND::Circle);
		tTrack.fRadius = 100.f;
		tTrack.iWarnMs = 2000;
		tTrack.iTrackMs = 1000;
		tTrack.strVisualId = "circle";
		vecPresets.push_back(tTrack);

		Shared::HAZARD_PRESET tTrackBig = tTrack;	// HZ_TRACK_BOSS용 큰 원
		tTrackBig.strId = "track_big";
		tTrackBig.fRadius = 200.f;
		vecPresets.push_back(tTrackBig);
		return vecPresets;
	}

	// tool-hazard 6단계 [임시] 줍기 프리셋: 피우 구슬 하나 (작업 문서 6단계 툴 기본값)
	std::vector<Shared::PICKUP_PRESET> Make_DefaultPickupPresets()
	{
		Shared::PICKUP_PRESET tOrb{};
		tOrb.strId = "blood_orb";
		tOrb.fRadius = 20.f;
		tOrb.iLifeMs = 3000;
		tOrb.eEffect = Shared::PICKUP_EFFECT::HealPercent;
		tOrb.fEffectValue = 10.f;
		tOrb.fFloatHeight = 40.f;
		tOrb.strVisualId = "blood_orb";
		return { tOrb };
	}

	// std::visit용: 람다 여러 개를 오버로드 하나로 묶는다
	template<typename... Ts>
	struct OVERLOADED : Ts... { using Ts::operator()...; };
}

// 액션 종류마다 표시 문자열. 나머지를 전부 받는 람다를 두지 않는다:
// ACTION_DATA에 종류가 늘면 여기서 컴파일 오류가 나 빠뜨리지 않게
std::string Tool::Describe_TimelineAction(const Shared::ACTION_DATA& tData)
{
	return std::visit(OVERLOADED{
		[](const Shared::LOG_ACTION& tLog) -> std::string { return tLog.strText; },
		[](const Shared::TELEPORT_ACTION& tTeleport) -> std::string { return "Teleport " + Describe_Target(tTeleport.tTarget); },
		[](const Shared::CHASE_ACTION& tChase) -> std::string {
			char szText[96]{};
			sprintf_s(szText, "Chase v%.0f stop%.0f %ums", tChase.fSpeed, tChase.fStopDist, tChase.iDurationMs);
			return szText;
		},
		[](const Shared::MOVE_TO_ACTION& tMoveTo) -> std::string {
			char szText[64]{};
			sprintf_s(szText, " v%.0f %ums", tMoveTo.fSpeed, tMoveTo.iDurationMs);
			return "MoveTo " + Describe_Target(tMoveTo.tTarget) + szText;
		},
		[](const Shared::STOP_MOVE_ACTION&) -> std::string { return "StopMove"; },
		[](const Shared::FILL_HAZARD_ACTION& tFill) -> std::string {
			char szText[96]{};
			sprintf_s(szText, " gap%.0f band%.0f", tFill.fSpacing, tFill.fGapHalfDepth);
			return "FillHazard " + tFill.strPresetId + szText;
		},
		[](const Shared::WAIT_RANDOM_ACTION& tWait) -> std::string {
			char szText[64]{};
			sprintf_s(szText, "WaitRandom %u~%ums", tWait.iMinMs, tWait.iMaxMs);
			return szText;
		},
		[](const Shared::SPAWN_HAZARD_ACTION& tSpawn) -> std::string {
			return "SpawnHazard " + tSpawn.strPresetId + " " + Describe_Target(tSpawn.tPos) + " → " + Describe_Target(tSpawn.tTarget);
		},
		[](const Shared::SIGNAL_ACTION& tSignal) -> std::string { return "Signal " + tSignal.strSignal; },
	}, tData);
}

namespace
{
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
			[](const Shared::BOSS_TELEPORTED_EVENT& tEvent) -> std::string { return "BossTeleported " + Format_Vec2(tEvent.vPos); },
			[](const Shared::HAZARD_SPAWNED_EVENT& tEvent) -> std::string {
				return "HazardSpawned #" + std::to_string(tEvent.iId) + " " + tEvent.strPresetId + " " + Format_Vec2(tEvent.tGeometry.vCenter);
			},
			[](const Shared::HAZARD_CANCELLED_EVENT& tEvent) -> std::string { return "HazardCancelled #" + std::to_string(tEvent.iId); },
			[](const Shared::PICKUP_SPAWNED_EVENT& tEvent) -> std::string {
				return "PickupSpawned #" + std::to_string(tEvent.iId) + " " + tEvent.strPresetId + " " + Format_Vec2(tEvent.vPos)
					+ " from " + std::to_string(tEvent.iSourceSlot);
			},
			[](const Shared::PICKUP_TAKEN_EVENT& tEvent) -> std::string {
				return "PickupTaken #" + std::to_string(tEvent.iId) + " by " + std::to_string(tEvent.iSlot);
			},
			[](const Shared::PICKUP_EXPIRED_EVENT& tEvent) -> std::string { return "PickupExpired #" + std::to_string(tEvent.iId); },
			[](const Shared::PLAYER_DRAINED_EVENT& tEvent) -> std::string {
				char szText[64]{};
				sprintf_s(szText, "Drained %u %.0f%%", static_cast<uint32>(tEvent.iSlot), tEvent.fHpPercent);
				return szText;
			},
			[](const Shared::GIMMICK_GAUGE_EVENT& tEvent) -> std::string {
				return "Gauge " + tEvent.strGimmickId + " " + std::to_string(tEvent.iValue) + "/" + std::to_string(tEvent.iMax);
			},
			[](const Shared::PLAYER_DEBUFF_EVENT& tEvent) -> std::string {
				char szText[128]{};
				sprintf_s(szText, "Debuff mask %u slow %.1f %ums mash %u", static_cast<uint32>(tEvent.iSlotMask), tEvent.fSlowRatio,
					tEvent.iDurationMs, tEvent.iMashCount);
				return szText;
			},
			[](const Shared::TETHER_STATE_EVENT& tEvent) -> std::string {
				char szText[128]{};
				sprintf_s(szText, "Tether %s lines %u anchor %u tether %u shield %u", tEvent.isActive ? "on" : "off", static_cast<uint32>(tEvent.iLineMask),
					static_cast<uint32>(tEvent.iAnchor), static_cast<uint32>(tEvent.iTetherMask), static_cast<uint32>(tEvent.iShieldMask));
				return szText;
			},
			[](const Shared::TETHER_JUDGED_EVENT& tEvent) -> std::string {
				return "TetherJudged cut " + std::to_string(tEvent.iCutMask) + " killed " + std::to_string(tEvent.iKilledMask);
			},
		}, tData);
	}
}

void CBossSimState::Initialize(const Shared::CTileGrid* pGrid)
{
	m_pGrid = pGrid;

	// 서버와 같은 표준 조건 (HpBelow·HpAbove·Near·Far)
	Shared::Register_DefaultConditions(m_tRegistry);

	Restore_DefaultEntries();
	Rebuild_Selector();

	Restore_DefaultTimeline();
	Compile_Timeline();

	// 표를 만들고 방을 만든다 (방이 표를 빌려 쓴다)
	m_vecPickupPresets = Make_DefaultPickupPresets();
	Restore_DefaultHazardPresets();
	Rebuild_HazardTable();
}

void CBossSimState::Apply_BossData(const std::vector<Shared::HAZARD_PRESET>& vecHazards, const std::vector<Shared::PICKUP_PRESET>& vecPickups,
								   const Shared::BOSS_DATA& tBoss)
{
	m_vecHazardPresets = vecHazards;
	m_vecPickupPresets = vecPickups;
	m_iHazardPreset = 0;
	m_vecDataPatterns = tBoss.vecPatterns;

	m_vecEditEntries = tBoss.vecEntries;
	m_bEditDirty = true;

	m_bPainGimmick = tBoss.optPainGimmick.has_value();
	if (m_bPainGimmick)
		m_tPainGimmick = *tBoss.optPainGimmick;
	m_vecAmbientSpawns = tBoss.vecAmbientSpawns;
	m_optTetherTrial = tBoss.optTetherTrial;

	m_tBossDesc.fMaxHp = tBoss.fMaxHp;
	m_tBossDesc.iRepositionMinMs = tBoss.iRepositionMinMs;
	m_tBossDesc.iRepositionMaxMs = tBoss.iRepositionMaxMs;
	m_tBossDesc.fWalkSpeed = tBoss.fWalkSpeed;
	m_tBossDesc.fApproachDist = tBoss.fApproachDist;
	m_tBossDesc.vFootSize = tBoss.vFootSize;
	m_tBossDesc.iRecoverMs = tBoss.iRecoverMs;

	// 표(장판·줍기) → 방 순서 (방이 표를 빌려 쓴다), 그다음 선택기
	Rebuild_HazardTable();
	Rebuild_Selector();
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

size_t CBossSimState::Get_TimelineExampleCount()
{
	return std::size(TIMELINE_EXAMPLES);
}

const char* CBossSimState::Get_TimelineExampleName(size_t iIndex)
{
	return iIndex < std::size(TIMELINE_EXAMPLES) ? TIMELINE_EXAMPLES[iIndex].pName : "?";
}

void CBossSimState::Load_TimelineExample(size_t iIndex)
{
	if (iIndex >= std::size(TIMELINE_EXAMPLES))
		return;
	m_tEditTimeline = TIMELINE_EXAMPLES[iIndex].fnMake();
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
		m_vecTimelineLog.push_back(BOSS_TIMELINE_LOG{ iElapsed, Describe_TimelineAction(*pData) });
}

// ---- 3단계: 방 이벤트 로그 ----

bool CBossSimState::Create_Room()
{
	m_bRoomPlaying = false;
	m_fRoomAcc = 0.f;
	m_arrSlotJoined.fill(false);
	m_vecRoomLog.clear();
	m_vecToolHazards.clear();
	m_iLastRoomStepTick = 0;
	m_iRoomHitCount = 0;
	m_vecToolPickups.clear();
	m_arrPickupClaim.fill(0);
	m_arrSlotStatus.fill(TOOL_SLOT_STATUS{});
	m_iPainGauge = 0;
	m_iPainGaugeMax = 0;
	m_tTether = {};
	// 방이 보스를 들고 있으므로 방을 바꾸면 보스 관련 기록도 버린다
	m_pBossForHp = nullptr;
	m_strBossError.clear();
	Clear_BossTracking();
	m_deqBossTrail.clear();

	// 장판 표는 틱 길이로 ms를 틱으로 바꿔 둔다. 방 틱 길이가 바뀌었으면 표도 다시 만든다 (방을 먼저 없앤다)
	m_pRoom.reset();
	if (m_iHazardTableTickMs != m_iRoomTickMs)
		Build_HazardTableOnly();

	Shared::ROOM_DESC tDesc{};
	tDesc.iTickMs = m_iRoomTickMs;
	tDesc.iSeed = m_iRoomSeed;
	tDesc.pGrid = m_pGrid;
	tDesc.pHazards = Get_HazardTable();		// 없으면 방이 장판 요청을 거부한다
	tDesc.pPickups = Get_PickupTable();		// 없으면 방이 줍기 물체 요청을 거부한다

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
	// 줍기 신청은 입력이라 Step 전에 넣는다 (방이 Step 맨 앞에서 처리)
	Claim_TouchingPickups();
	m_pRoom->Step();
	m_iLastRoomStepTick = m_pRoom->Get_Tick() - 1;	// Step은 끝에서 틱을 하나 올린다
	Drain_RoomEvents();		// 순간이동은 여기서 궤적에 들어간다. 장판 생성·취소도 여기서 툴 목록에 반영
	Update_ToolHazardsAfterStep();

	// 이번 틱 끝의 보스 위치 (이동 계산은 보스가 한다. 툴은 기록만)
	if (const Shared::CBoss* pBoss = m_pRoom->Get_Boss())
		Push_BossTrail(pBoss->Get_Pos(), false);
}

void CBossSimState::Update_Room(float fTimeDelta)
{
	Update_ToolHazardFade(fTimeDelta);	// 취소 흐려짐은 재생과 상관없이 실제 시간으로
	Update_PickupFlight(fTimeDelta);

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
		// 궤적: 순간이동은 걷기와 구분해 그리도록 표시해 둔다
		else if (const Shared::BOSS_TELEPORTED_EVENT* pTeleported = std::get_if<Shared::BOSS_TELEPORTED_EVENT>(&tEvent.data))
		{
			Push_BossTrail(pTeleported->vPos, true);
		}
		// 장판: 이벤트만으로 툴 목록을 만든다 (클라이언트와 같은 경로). 경과는 이벤트 틱부터 센다
		else if (const Shared::HAZARD_SPAWNED_EVENT* pSpawned = std::get_if<Shared::HAZARD_SPAWNED_EVENT>(&tEvent.data))
		{
			const Shared::CHazardTable* pTable = Get_HazardTable();
			const Shared::COMPILED_HAZARD* pHazard = pTable ? pTable->Find(pSpawned->strPresetId) : nullptr;
			if (nullptr != pHazard)
			{
				TOOL_HAZARD tHazard{ pSpawned->iId, pHazard, pSpawned->tGeometry, tEvent.iTick };
				tHazard.eTrack = pSpawned->eTrack;
				tHazard.iTrackSlot = pSpawned->iTrackSlot;
				tHazard.vSourcePos = pSpawned->vSourcePos;
				tHazard.fSourceHeight = pSpawned->fSourceHeight;
				m_vecToolHazards.push_back(tHazard);
			}
		}
		else if (const Shared::HAZARD_CANCELLED_EVENT* pCancelled = std::get_if<Shared::HAZARD_CANCELLED_EVENT>(&tEvent.data))
		{
			for (TOOL_HAZARD& tHazard : m_vecToolHazards)
			{
				if (tHazard.iId == pCancelled->iId)
					tHazard.fCancelFade = HAZARD_CANCEL_FADE_SEC;
			}
		}
		// 6단계 줍기 물체: 이벤트로 툴 목록 (수명 원은 받은 틱부터)
		else if (const Shared::PICKUP_SPAWNED_EVENT* pPickup = std::get_if<Shared::PICKUP_SPAWNED_EVENT>(&tEvent.data))
		{
			const Shared::CPickupTable* pTable = Get_PickupTable();
			const Shared::COMPILED_PICKUP* pPreset = pTable ? pTable->Find(pPickup->strPresetId) : nullptr;
			if (nullptr != pPreset)
			{
				TOOL_PICKUP tPickup{ pPickup->iId, pPreset, pPickup->vPos, tEvent.iTick, pPickup->iSourceSlot };
				tPickup.vSourcePos = pPickup->iSourceSlot < Shared::MAX_PLAYERS ? m_arrPlayerPos[pPickup->iSourceSlot] : pPickup->vPos;
				m_vecToolPickups.push_back(tPickup);
			}
		}
		else if (const Shared::PICKUP_TAKEN_EVENT* pTaken = std::get_if<Shared::PICKUP_TAKEN_EVENT>(&tEvent.data))
		{
			// 주운 슬롯의 클라가 효과를 자기 값에 반영한다 (툴은 슬롯마다 그 클라 역할)
			auto itr = std::find_if(m_vecToolPickups.begin(), m_vecToolPickups.end(),
				[pTaken](const TOOL_PICKUP& tPickup) { return tPickup.iId == pTaken->iId; });
			if (itr != m_vecToolPickups.end())
			{
				const Shared::PICKUP_PRESET& tPreset = itr->pPreset->tData;
				if (pTaken->iSlot < Shared::MAX_PLAYERS && Shared::PICKUP_EFFECT::HealPercent == tPreset.eEffect)
				{
					float& fHp = m_arrSlotStatus[pTaken->iSlot].fHpPercent;
					fHp = (std::min)(fHp + tPreset.fEffectValue, 100.f);
				}
				m_vecToolPickups.erase(itr);
			}
		}
		else if (const Shared::PICKUP_EXPIRED_EVENT* pExpired = std::get_if<Shared::PICKUP_EXPIRED_EVENT>(&tEvent.data))
		{
			std::erase_if(m_vecToolPickups, [pExpired](const TOOL_PICKUP& tPickup) { return tPickup.iId == pExpired->iId; });
		}
		else if (const Shared::PLAYER_DRAINED_EVENT* pDrained = std::get_if<Shared::PLAYER_DRAINED_EVENT>(&tEvent.data))
		{
			if (pDrained->iSlot < Shared::MAX_PLAYERS)
			{
				float& fHp = m_arrSlotStatus[pDrained->iSlot].fHpPercent;
				fHp = (std::max)(fHp - pDrained->fHpPercent, 0.f);
			}
		}
		else if (const Shared::GIMMICK_GAUGE_EVENT* pGauge = std::get_if<Shared::GIMMICK_GAUGE_EVENT>(&tEvent.data))
		{
			m_iPainGauge = pGauge->iValue;
			m_iPainGaugeMax = pGauge->iMax;
		}
		else if (const Shared::TETHER_STATE_EVENT* pTether = std::get_if<Shared::TETHER_STATE_EVENT>(&tEvent.data))
		{
			m_tTether = *pTether;
		}
		else if (const Shared::TETHER_JUDGED_EVENT* pJudged = std::get_if<Shared::TETHER_JUDGED_EVENT>(&tEvent.data))
		{
			// 쉴드 없는 슬롯 즉사 (반영은 그 슬롯의 클라 역할)
			for (uint8 iSlot = 0; iSlot < Shared::MAX_PLAYERS; ++iSlot)
				if (0 != (pJudged->iKilledMask & (1u << iSlot)))
					m_arrSlotStatus[iSlot].fHpPercent = 0.f;
		}
		else if (const Shared::PLAYER_DEBUFF_EVENT* pDebuff = std::get_if<Shared::PLAYER_DEBUFF_EVENT>(&tEvent.data))
		{
			const uint32 iTickMs = (std::max)(m_pRoom->Get_TickMs(), 1u);
			const uint32 iTicks = (pDebuff->iDurationMs + iTickMs - 1) / iTickMs;
			for (uint8 iSlot = 0; iSlot < Shared::MAX_PLAYERS; ++iSlot)
			{
				if (0 == (pDebuff->iSlotMask & (1u << iSlot)))
					continue;
				TOOL_SLOT_STATUS& tStatus = m_arrSlotStatus[iSlot];
				tStatus.iDebuffEndTick = tEvent.iTick + iTicks;
				tStatus.fSlowRatio = pDebuff->fSlowRatio;
				tStatus.iMashCount = pDebuff->iMashCount;
			}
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

const char* Tool::Get_MoveAnchorName(Shared::MOVE_ANCHOR eAnchor)
{
	switch (eAnchor)
	{
	case Shared::MOVE_ANCHOR::World:			return "World";
	case Shared::MOVE_ANCHOR::NearestPlayer:	return "NearestPlayer";
	case Shared::MOVE_ANCHOR::MapCenter:		return "MapCenter";
	case Shared::MOVE_ANCHOR::MapLeft:			return "MapLeft";
	case Shared::MOVE_ANCHOR::MapRight:			return "MapRight";
	case Shared::MOVE_ANCHOR::MapRandomSide:	return "MapRandomSide";
	case Shared::MOVE_ANCHOR::Self:				return "Self";
	case Shared::MOVE_ANCHOR::SelfRandom:		return "SelfRandom";
	case Shared::MOVE_ANCHOR::SelfTowardCenter:	return "SelfTowardCenter";
	case Shared::MOVE_ANCHOR::OppositeSide:		return "OppositeSide";
	case Shared::MOVE_ANCHOR::RandomSideAtPlayer:	return "RandomSideAtPlayer";
	case Shared::MOVE_ANCHOR::NearestPlayerRandomSide:	return "NearestPlayerRandomSide";
	case Shared::MOVE_ANCHOR::SelfAtPlayerDepth:	return "SelfAtPlayerDepth";
	case Shared::MOVE_ANCHOR::MapRandom:			return "MapRandom";
	default:									return "?";
	}
}

const char* Tool::Get_HazardKindName(Shared::HAZARD_KIND eKind)
{
	switch (eKind)
	{
	case Shared::HAZARD_KIND::Circle:	return "원";
	case Shared::HAZARD_KIND::Ring:		return "고리";
	case Shared::HAZARD_KIND::Box:		return "사각형";
	case Shared::HAZARD_KIND::Line:		return "직선";
	case Shared::HAZARD_KIND::Sector:	return "부채꼴";
	default:							return "?";
	}
}

const char* Tool::Get_HazardPhaseName(Shared::HAZARD_PHASE ePhase)
{
	switch (ePhase)
	{
	case Shared::HAZARD_PHASE::Warning:		return "Warning";
	case Shared::HAZARD_PHASE::Active:		return "Active";
	case Shared::HAZARD_PHASE::Finished:	return "Finished";
	default:								return "?";
	}
}

bool CBossSimState::Build_BossData(Shared::BOSS_DATA& tOut)
{
	tOut = Shared::BOSS_DATA{};
	tOut.strId = "TestBoss";
	tOut.fMaxHp = m_tBossDesc.fMaxHp;
	tOut.iRepositionMinMs = m_tBossDesc.iRepositionMinMs;
	tOut.iRepositionMaxMs = m_tBossDesc.iRepositionMaxMs;
	tOut.fWalkSpeed = m_tBossDesc.fWalkSpeed;
	tOut.fApproachDist = m_tBossDesc.fApproachDist;
	tOut.vFootSize = m_tBossDesc.vFootSize;
	tOut.iRecoverMs = m_tBossDesc.iRecoverMs;

	if (m_bSinglePatternMode)
	{
		// 단일 패턴: 변환한 시간표 하나만 반복 (조건 없음 → 매번 이 항목이 선택된다)
		if (!m_optCompiledSource.has_value())
		{
			m_strBossError = "단일 패턴 모드: 변환한 시간표가 없다 (보스 타임라인 창에서 변환)";
			return false;
		}
		Shared::PATTERN_ENTRY tEntry;
		tEntry.strPatternID = m_optCompiledSource->strID;
		tEntry.eCategory = Shared::PATTERN_CATEGORY::Strong;
		tEntry.iWeight = 1;
		tOut.vecEntries.push_back(tEntry);
	}
	else
	{
		if (m_vecBuiltEntries.empty())
		{
			m_strBossError = "선택기가 없다 (보스 검사 창에서 선택기 다시 만들기)";
			return false;
		}
		tOut.vecEntries = m_vecBuiltEntries;
	}

	// 시간표: 2단계에서 변환한 것 + 보스 데이터 파일 패턴(같은 ID 는 변환한 것이 우선) + 나머지 항목 ID는 [임시]
	m_vecPlaceholderIDs.clear();
	if (m_optCompiledSource.has_value())
		tOut.vecPatterns.push_back(*m_optCompiledSource);
	for (const Shared::PATTERN_DATA& tPattern : m_vecDataPatterns)
	{
		if (m_optCompiledSource.has_value() && m_optCompiledSource->strID == tPattern.strID)
			continue;
		tOut.vecPatterns.push_back(tPattern);
	}

	// 6단계: 피우 기믹 (구슬 프리셋이 줍기 표에 없으면 CBoss::Create가 실패한다)
	if (m_bPainGimmick)
		tOut.optPainGimmick = m_tPainGimmick;
	// 보스 데이터 파일의 기믹 부품 (주기 장판, 줄기 끊기). 프리셋이 표에 없으면 CBoss::Create 가 실패한다
	tOut.vecAmbientSpawns = m_vecAmbientSpawns;
	tOut.optTetherTrial = m_optTetherTrial;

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

	std::unique_ptr<Shared::CBoss> pBoss = Shared::CBoss::Create(tData, m_tRegistry, Get_HazardTable(), Get_PickupTable(),
		m_pRoom->Get_TickMs(), m_tBossDesc.vSpawnPos, &m_strBossError);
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
	m_vSpawnedFootSize = tData.vFootSize;
	m_fSpawnedApproachDist = tData.fApproachDist;
	Clear_BossTracking();
	m_iRepositionStartTick = m_pRoom->Get_Tick();	// 첫 Step에서 Reposition으로 시작한다

	m_deqBossTrail.clear();
	Push_BossTrail(pRaw->Get_Pos(), false);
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
	tInput.iPickupClaimId = m_arrPickupClaim[iSlot];
	tInput.iInputTick = m_pRoom->Get_Tick();		// 툴은 방 틱 (호스트는 프레임 패킷 틱을 바꿔 넣는다)
	m_pRoom->Set_PlayerInput(iSlot, tInput);
}

void CBossSimState::Clear_BossTracking()
{
	m_optCurrentPattern.reset();
	m_iPatternStartTick = 0;
	m_iRepositionStartTick = 0;
}

void CBossSimState::Push_BossTrail(Shared::VEC2 vPos, bool bTeleported)
{
	m_deqBossTrail.push_back(BOSS_TRAIL_POINT{ vPos, bTeleported });
	while (m_deqBossTrail.size() > TRAIL_MAX)
		m_deqBossTrail.pop_front();
}

uint32 CBossSimState::Elapsed_Since(uint32 iStartTick) const
{
	// 방 Step은 보스 Step 뒤에 틱을 올리므로 마지막 보스 Step의 틱 = 방 틱 - 1
	const uint32 iRoomTick = Get_RoomTick();
	if (0 == iRoomTick || iRoomTick - 1 < iStartTick)
		return 0;
	return iRoomTick - 1 - iStartTick;
}

// ---- tool-hazard 2단계: 장판 표·미리보기 ----

void CBossSimState::Modify_HazardPresets(const std::function<void(std::vector<Shared::HAZARD_PRESET>&)>& fnModify)
{
	fnModify(m_vecHazardPresets);
	m_bHazardPresetsDirty = true;
}

void CBossSimState::Restore_DefaultHazardPresets()
{
	m_vecHazardPresets = Make_DefaultHazardPresets();
	m_bHazardPresetsDirty = true;
}

bool CBossSimState::Rebuild_HazardTable()
{
	// 방(과 보스)이 표 안의 프리셋을 포인터로 들고 있다 → 표를 바꾸기 전에 방부터 없애고, 표를 만든 뒤 방을 다시 만든다
	m_pRoom.reset();
	Build_HazardTableOnly();
	Create_Room();
	return m_optHazardTable.has_value();
}

void CBossSimState::Build_HazardTableOnly()
{
	m_optHazardTable.reset();
	m_strHazardTableError.clear();
	m_optHazardTable = Shared::CHazardTable::Create(m_vecHazardPresets, m_iRoomTickMs, &m_strHazardTableError);
	m_iHazardTableTickMs = m_iRoomTickMs;
	// 줍기 표도 같은 틱 길이로 (편집 UI 없음. 장판 표를 다시 만들 때 함께)
	m_optPickupTable.reset();
	m_strPickupTableError.clear();
	m_optPickupTable = Shared::CPickupTable::Create(m_vecPickupPresets, m_iRoomTickMs, &m_strPickupTableError);
	if (m_optHazardTable.has_value())
		m_bHazardPresetsDirty = false;

	Rebuild_HazardGeometry();
	Restart_HazardPreview();
}

void CBossSimState::Select_HazardPreset(size_t iIndex)
{
	m_iHazardPreset = iIndex;
	Rebuild_HazardGeometry();
	Restart_HazardPreview();
}

const Shared::COMPILED_HAZARD* CBossSimState::Find_SelectedHazard() const
{
	if (!m_optHazardTable.has_value() || m_iHazardPreset >= m_vecHazardPresets.size())
		return nullptr;
	return m_optHazardTable->Find(m_vecHazardPresets[m_iHazardPreset].strId);
}

void CBossSimState::Set_HazardPos(Shared::VEC2 vPos)
{
	m_vHazardPos = vPos;
	Rebuild_HazardGeometry();
}

void CBossSimState::Set_HazardTarget(Shared::VEC2 vTarget)
{
	m_vHazardTarget = vTarget;
	Rebuild_HazardGeometry();
}

void CBossSimState::Rebuild_HazardGeometry()
{
	m_optHazardGeometry.reset();
	m_strHazardGeometryError.clear();

	// 크기는 표가 검사한 값(변환 결과의 원본)을 쓴다. 편집본은 0 같은 잘못된 값일 수 있다
	const Shared::COMPILED_HAZARD* pHazard = Find_SelectedHazard();
	if (nullptr == pHazard)
	{
		m_strHazardGeometryError = "표에 없는 프리셋이다 (표 다시 만들기)";
		return;
	}

	// 모양 계산은 방과 같은 SharedLib 함수 하나 (Line·Sector는 vTarget을 쓴다. 같은 점이면 nullopt)
	m_optHazardGeometry = Shared::Build_HazardGeometry(pHazard->tData, m_vHazardPos, m_vHazardTarget);
	if (!m_optHazardGeometry.has_value())
		m_strHazardGeometryError = "배치가 잘못됐다 (직선·부채꼴의 위치와 목표가 같다)";
}

void CBossSimState::Step_HazardPreview()
{
	++m_iHazardElapsed;

	// 이 틱의 때림 판정 (SharedLib). 맞는 틱에만 true
	const Shared::COMPILED_HAZARD* pHazard = Find_SelectedHazard();
	if (nullptr != pHazard && m_optHazardGeometry.has_value()
		&& Shared::Is_HitByHazard(*pHazard, *m_optHazardGeometry, m_iHazardElapsed, m_tHazardDummy))
	{
		++m_iPreviewHitCount;
		m_iPreviewLastHitTick = m_iHazardElapsed;
	}
}

void CBossSimState::Update_HazardPreview(float fTimeDelta)
{
	if (!m_bHazardPlaying || 0 == m_iHazardTableTickMs)
		return;

	const Shared::COMPILED_HAZARD* pHazard = Find_SelectedHazard();
	if (nullptr == pHazard)
	{
		m_bHazardPlaying = false;
		return;
	}

	const float fTickSec = static_cast<float>(m_iHazardTableTickMs) / 1000.f;
	m_fHazardAcc += fTimeDelta;
	while (m_fHazardAcc >= fTickSec)
	{
		m_fHazardAcc -= fTickSec;
		Step_HazardPreview();
		if (Shared::HAZARD_PHASE::Finished == Shared::Get_HazardPhase(*pHazard, m_iHazardElapsed))
		{
			m_bHazardPlaying = false;
			break;
		}
	}
}

// ---- tool-hazard 4단계: 방 장판 (이벤트로 만든 툴 목록) ----

uint32 CBossSimState::Get_ToolHazardElapsed(const TOOL_HAZARD& tHazard) const
{
	return m_iLastRoomStepTick >= tHazard.iStartTick ? m_iLastRoomStepTick - tHazard.iStartTick : 0;
}

size_t CBossSimState::Get_ToolHazardLiveCount() const
{
	return static_cast<size_t>(std::count_if(m_vecToolHazards.begin(), m_vecToolHazards.end(),
		[](const TOOL_HAZARD& tHazard) { return tHazard.fCancelFade < 0.f; }));
}

void CBossSimState::Set_HazardDummyPos(Shared::VEC2 vPos)
{
	m_tHazardDummy.vFloorPos = vPos;
	if (m_bSlot0FollowsDummy)
		Set_PlayerPos(0, vPos);
}

uint32 CBossSimState::Get_ToolPickupElapsed(const TOOL_PICKUP& tPickup) const
{
	return m_iLastRoomStepTick >= tPickup.iStartTick ? m_iLastRoomStepTick - tPickup.iStartTick : 0;
}

void CBossSimState::Update_PickupFlight(float fTimeDelta)
{
	for (TOOL_PICKUP& tPickup : m_vecToolPickups)
		tPickup.fFlightSec = (std::min)(tPickup.fFlightSec + fTimeDelta, PICKUP_FLIGHT_SEC);
}

void CBossSimState::Claim_TouchingPickups()
{
	for (uint8 iSlot = 0; iSlot < Shared::MAX_PLAYERS; ++iSlot)
	{
		uint32 iClaim = 0;
		if (m_bAutoPickup && m_arrSlotJoined[iSlot])
		{
			// 감지는 클라(툴) 몫: 내 위치와 겹친 첫 물체. 서버는 겹침을 다시 보지 않는다 (D37)
			for (const TOOL_PICKUP& tPickup : m_vecToolPickups)
			{
				if (Shared::Is_TouchingPickup(*tPickup.pPreset, tPickup.vPos, m_arrPlayerPos[iSlot], m_tHazardDummy.fRadius))
				{
					iClaim = tPickup.iId;
					break;
				}
			}
		}
		m_arrPickupClaim[iSlot] = iClaim;
		Apply_PlayerInput(iSlot);
	}
}

Shared::VEC2 CBossSimState::Get_TrackTargetPos(const TOOL_HAZARD& tHazard) const
{
	switch (tHazard.eTrack)
	{
	case Shared::HAZARD_TRACK::Player:
		if (tHazard.iTrackSlot < Shared::MAX_PLAYERS && m_arrSlotJoined[tHazard.iTrackSlot])
			return m_arrPlayerPos[tHazard.iTrackSlot];
		break;
	case Shared::HAZARD_TRACK::Boss:
		if (const Shared::CBoss* pBoss = Get_Boss())
			return pBoss->Get_Pos();
		break;
	default:
		break;
	}
	return tHazard.tGeometry.vCenter;
}

void CBossSimState::Update_ToolHazardsAfterStep()
{
	for (TOOL_HAZARD& tHazard : m_vecToolHazards)
	{
		if (tHazard.fCancelFade >= 0.f)
			continue;
		const uint32 iElapsed = Get_ToolHazardElapsed(tHazard);
		// 추적: 대상 위치로 중심을 옮기다 추적 틱에 고정 (고정 위치는 툴 = 이 클라 화면 기준, D36). 판정은 옮긴 모양으로
		if (Shared::HAZARD_TRACK::None != tHazard.eTrack)
			tHazard.tGeometry.vCenter = Shared::Update_TrackedCenter(*tHazard.pHazard, tHazard.tTrackState, iElapsed, Get_TrackTargetPos(tHazard));
		if (Shared::Is_HitByHazard(*tHazard.pHazard, tHazard.tGeometry, iElapsed, m_tHazardDummy))
		{
			++m_iRoomHitCount;
			m_vecRoomLog.push_back(BOSS_ROOM_LOG{ m_iLastRoomStepTick,
				"HIT #" + std::to_string(tHazard.iId) + " " + tHazard.pHazard->tData.strId + " (경과 " + std::to_string(iElapsed) + "틱)" });
		}
	}

	// 끝난 장판은 방과 같은 경과로 지운다 (방 Update_Hazards와 같은 계산 → 두 목록 수가 같아야 한다)
	std::erase_if(m_vecToolHazards, [this](const TOOL_HAZARD& tHazard)
	{
		return tHazard.fCancelFade < 0.f
			&& Shared::HAZARD_PHASE::Finished == Shared::Get_HazardPhase(*tHazard.pHazard, Get_ToolHazardElapsed(tHazard));
	});
}

void CBossSimState::Update_ToolHazardFade(float fTimeDelta)
{
	for (TOOL_HAZARD& tHazard : m_vecToolHazards)
	{
		if (tHazard.fCancelFade >= 0.f)
			tHazard.fCancelFade = (std::max)(tHazard.fCancelFade - fTimeDelta, 0.f);
	}
	std::erase_if(m_vecToolHazards, [](const TOOL_HAZARD& tHazard) { return 0.f == tHazard.fCancelFade; });
}
