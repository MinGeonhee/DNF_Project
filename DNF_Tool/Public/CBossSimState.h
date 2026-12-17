#pragma once

// [임시] RoomTypes.h(PatternData.h·CRoom.h가 포함)가 std::numeric_limits<float>::max()를 괄호 없이 쓴다.
// 툴 pch는 NOMINMAX 없이 Windows.h를 포함해 max 매크로와 충돌하므로 SharedLib include를 모두 감싼다
// (SharedLib가 (std::numeric_limits<float>::max)()로 바뀌면 지운다. 작업 문서 SharedLib 요청)
#pragma push_macro("max")
#undef max
#include "CPatternSelector.h"
#include "CTimelineRunner.h"
#include "CRoom.h"
#include "CHazardTable.h"
#include "PickupData.h"
#include "BossData.h"
#pragma pop_macro("max")
#include <array>
#include <deque>
#include <functional>

NS_BEGIN(Tool)

// 패턴 선택기를 N회 돌린 결과 집계. 툴은 세기만 한다 (선택 규칙은 SharedLib CPatternSelector).
// "Reset 후 실행"·선택기 다시 만들기 때 지운다. "실행"은 이어서 쌓는다.
struct BOSS_SELECT_STATS
{
	static constexpr size_t		RECENT_MAX = 40;
	static constexpr size_t		CATEGORY_COUNT = static_cast<size_t>(Shared::PATTERN_CATEGORY::END);

	uint32								iTotalRuns{ 0 };
	uint32								iFailCount{ 0 };			// Select가 nullopt (재정비)
	uint32								iSameCategoryCount{ 0 };	// 직전 선택과 같은 카테고리가 나온 횟수
	std::vector<uint32>					vecEntryCounts;				// 선택기 항목 인덱스별 횟수
	std::array<uint32, CATEGORY_COUNT>	arrCategoryCounts{};
	std::deque<std::optional<size_t>>	deqRecent;					// 최근 RECENT_MAX회, 오래된 것부터 (nullopt = 실패)
	std::optional<Shared::PATTERN_CATEGORY>	optLastCategory;		// 직전 성공 선택의 카테고리
};

// 타임라인 실행기가 꺼낸 액션 하나 (표시용)
struct BOSS_TIMELINE_LOG
{
	uint32			iElapsedTick{ 0 };	// 패턴 시작부터 지난 틱 (꺼낸 시점)
	std::string		strText;
};

// 방에서 꺼낸 이벤트 하나 (표시용)
struct BOSS_ROOM_LOG
{
	uint32			iTick{ 0 };			// 이벤트가 난 방 틱 (ROOM_EVENT::iTick)
	std::string		strText;
};

// 보스 소환 입력 (BOSS_DATA의 수치 부분 + 소환 위치). 항목·시간표는 1·2단계 것을 쓴다.
// 이동 값은 입력 제한을 두지 않는다 (0·음수로 생성 실패를 볼 수 있게)
struct BOSS_SPAWN_DESC
{
	float			fMaxHp{ 1000.f };
	uint32			iRepositionMinMs{ 500 };
	uint32			iRepositionMaxMs{ 1000 };
	Shared::VEC2	vSpawnPos{ 300.f, 150.f };
	float			fWalkSpeed{ 100.f };		// 재정비 중 걷는 속도 (초당 월드 픽셀)
	float			fApproachDist{ 80.f };		// 이만큼 가까우면 멈춘다
	Shared::VEC2	vFootSize{ 50.f, 25.f };	// 발밑 박스 크기
	uint32			iRecoverMs{ 0 };			// 패턴이 끝나고 걷기 전까지 서 있는 시간
};

// 보스 위치 기록 한 점 (장면의 궤적용). bTeleported = 직전 점에서 이 점까지가 순간이동
struct BOSS_TRAIL_POINT
{
	Shared::VEC2	vPos;
	bool			bTeleported{ false };
};

// tool-hazard 4단계: 방 이벤트(HAZARD_SPAWNED)로 만든 툴 쪽 장판 하나. 판정은 이 목록으로 한다 (클라이언트 경로 검증)
struct TOOL_HAZARD
{
	uint32							iId{ 0 };
	const Shared::COMPILED_HAZARD*	pHazard{ nullptr };		// 표 안 (빌린 것. 표를 바꾸면 방과 함께 목록도 버린다)
	Shared::HAZARD_GEOMETRY			tGeometry;
	uint32							iStartTick{ 0 };		// 이벤트 틱 = 방의 시작 틱
	float							fCancelFade{ -1.f };	// 0 이상이면 취소됨, 남은 흐려짐 시간 (초)

	// 5단계 추적 (D36): 방 Step마다 대상 위치로 tGeometry.vCenter를 갱신하다 iTrackTicks에 고정 (SharedLib Update_TrackedCenter)
	Shared::HAZARD_TRACK			eTrack{ Shared::HAZARD_TRACK::None };
	uint8							iTrackSlot{ Shared::INVALID_SLOT };
	Shared::HAZARD_TRACK_STATE		tTrackState;
	// 연출 투사체(마름모) 출발점. 높이 0이면 그리지 않는다
	Shared::VEC2					vSourcePos{};
	float							fSourceHeight{ 0.f };
};
constexpr float	HAZARD_CANCEL_FADE_SEC = 0.3f;

// tool-hazard 6단계: 방 이벤트(PICKUP_SPAWNED)로 만든 툴 쪽 줍기 물체 하나. 줍기 감지는 이 목록으로 한다 (D37: 감지는 클라)
struct TOOL_PICKUP
{
	uint32							iId{ 0 };
	const Shared::COMPILED_PICKUP*	pPreset{ nullptr };		// 줍기 표 안 (빌린 것)
	Shared::VEC2					vPos{};					// 떨어진 자리
	uint32							iStartTick{ 0 };		// 이벤트 틱. 수명 원은 여기부터 센다 (받은 순간부터 내 시계)
	uint8							iSourceSlot{ Shared::INVALID_SLOT };
	Shared::VEC2					vSourcePos{};			// 받은 순간의 그 슬롯 위치 (튀어나오는 연출 출발점)
	float							fFlightSec{ 0.f };		// 튀어나온 뒤 지난 실제 시간 (연출만)
};
constexpr float	PICKUP_FLIGHT_SEC = 0.3f;

// 6단계: 슬롯별 표시 값 (툴 가상값. 플레이어 상태는 팀원 영역이라 표시만)
struct TOOL_SLOT_STATUS
{
	float			fHpPercent{ 100.f };	// PLAYER_DRAINED면 빼고, 내 슬롯 PICKUP_TAKEN이면 프리셋 효과만큼 더한다
	uint32			iDebuffEndTick{ 0 };	// PLAYER_DEBUFF 끝 틱 (방 틱). 0 = 없음
	float			fSlowRatio{ 1.f };
	uint32			iMashCount{ 0 };
};

// 보스 상태 이름 (이벤트 문자열·창 표시 공용)
const char*	Get_BossStateName(Shared::BOSS_STATE eState);
const char*	Get_CombatStateName(Shared::COMBAT_STATE eState);
// 이동 목표 앵커 이름 (액션 문자열·시간표 편집 콤보 공용)
const char*	Get_MoveAnchorName(Shared::MOVE_ANCHOR eAnchor);
constexpr size_t	MOVE_ANCHOR_COUNT = static_cast<size_t>(Shared::MOVE_ANCHOR::END);	// MOVE_ANCHOR 종류 수
// 장판 배치 방식 이름 (장판 창 표시 공용)
const char*	Get_HazardKindName(Shared::HAZARD_KIND eKind);
constexpr size_t	HAZARD_KIND_COUNT = 5;	// HAZARD_KIND 종류 수 (Circle ~ Sector)
const char*	Get_HazardPhaseName(Shared::HAZARD_PHASE ePhase);
// 시간표 액션 표시 문자열 (꺼낸 액션 기록·변환 결과 표 공용. 종류가 늘면 컴파일 오류가 나게 visit으로 만든다)
std::string	Describe_TimelineAction(const Shared::ACTION_DATA& tData);

// Simulation 탭의 보스 로직 검사 상태 ("서버 역할"). SharedLib 보스 부품을 부르는 곳은 여기뿐이다.
// 충돌 검사 상태(CSimulationState)와 책임이 달라 따로 둔다.
// 1단계: 패턴 선택기 분포 (항목 편집 → 선택기 생성 → 고정 문맥으로 N회 선택 → 집계)
// 2단계: 타임라인 (시간표 편집 → Compile_Pattern → CTimelineRunner로 틱 진행)
// 3단계: 방 이벤트 로그 (CRoom 생성 → 슬롯 참가/퇴장·틱 진행 → Drain_Events 기록)
// 4단계: 보스 연결 (1·2단계 데이터로 BOSS_DATA → CBoss::Create → 방에 소환, 방 Step이 보스를 진행)
// 5단계: 보스 이동 (이동 값·이동 액션 편집, 단일 패턴 검사 모드, 위치 궤적 기록. 그리기는 CSimulationTool)
// tool-hazard: 장판 표(테스트 프리셋) 하나를 들고 방·보스에 같은 포인터로 빌려 준다. 미리보기는 모양·경과만 든다
// 4단계에서 두 데이터를 묶어 보스에 넘기므로 한 상태 타입에 둔다
class CBossSimState final
{
public:
	// 테스트 조건 등록, 기본 항목, 선택기 생성, 방 생성.
	// pGrid는 방이 쓰는 격자 (소유하지 않는다. CSimulationState의 테스트 격자를 빌려 쓴다 → 이 상태보다 오래 살아야 한다)
	void		Initialize(const Shared::CTileGrid* pGrid);

	// ---- tool-hazard 2단계: 장판 표·미리보기 (모양·시간 단계 계산은 SharedLib. 툴은 배치와 경과만 든다) ----
	const std::vector<Shared::HAZARD_PRESET>&	Get_HazardPresets() const	{ return m_vecHazardPresets; }
	void		Modify_HazardPresets(const std::function<void(std::vector<Shared::HAZARD_PRESET>&)>& fnModify);
	void		Restore_DefaultHazardPresets();		// 표는 다시 만들지 않는다 (dirty)
	bool		Is_HazardPresetsDirty() const	{ return m_bHazardPresetsDirty; }
	// 편집본으로 표를 다시 만든다. 방·보스가 표를 빌려 쓰므로 방도 다시 만든다 (참가·보스는 사라진다)
	bool		Rebuild_HazardTable();
	const Shared::CHazardTable*	Get_HazardTable() const	{ return m_optHazardTable ? &*m_optHazardTable : nullptr; }
	const std::string&	Get_HazardTableError() const	{ return m_strHazardTableError; }

	size_t		Get_HazardPresetIndex() const	{ return m_iHazardPreset; }
	void		Select_HazardPreset(size_t iIndex);
	// 고른 프리셋의 변환 결과. 표에 없으면(표를 다시 만들기 전에 ID를 바꿈) nullptr
	const Shared::COMPILED_HAZARD*	Find_SelectedHazard() const;

	Shared::VEC2	Get_HazardPos() const		{ return m_vHazardPos; }
	Shared::VEC2	Get_HazardTarget() const	{ return m_vHazardTarget; }
	void		Set_HazardPos(Shared::VEC2 vPos);			// 모양을 다시 만든다 (경과는 그대로)
	void		Set_HazardTarget(Shared::VEC2 vTarget);	// Line 끝점, Sector 바라볼 곳
	const std::optional<Shared::HAZARD_GEOMETRY>&	Get_HazardGeometry() const	{ return m_optHazardGeometry; }
	const std::string&	Get_HazardGeometryError() const	{ return m_strHazardGeometryError; }

	// 진행: 경과 틱만 센다. 단계(Warning/Active/Finished)는 Get_HazardPhase로 그때그때 구한다
	void		Restart_HazardPreview()			{ m_iHazardElapsed = 0; m_fHazardAcc = 0.f; m_iPreviewHitCount = 0; }
	void		Step_HazardPreview();			// 한 틱 + 그 틱의 때림 판정
	void		Set_HazardPlaying(bool bPlaying)	{ m_bHazardPlaying = bPlaying; m_fHazardAcc = 0.f; }
	bool		Is_HazardPlaying() const		{ return m_bHazardPlaying; }
	// 재생 중이면 표의 틱 길이마다 한 틱. Finished가 되면 스스로 멈춘다
	void		Update_HazardPreview(float fTimeDelta);
	uint32		Get_HazardElapsed() const		{ return m_iHazardElapsed; }
	uint32		Get_HazardTableTickMs() const	{ return m_iHazardTableTickMs; }

	// ---- tool-hazard 3·4단계: 판정 대상(더미)과 방 장판 ----
	// 판정 대상: 바닥 위치는 툴이 매 프레임 Simulation 더미 위치로 넣는다. 반지름은 정규화 공간 값
	const Shared::HAZARD_TARGET&	Get_HazardDummy() const	{ return m_tHazardDummy; }
	// 슬롯 0을 더미에 붙여 두면 슬롯 0 플레이어 위치도 함께 바뀐다 (추적 장판 대상·피하기 확인용)
	void		Set_HazardDummyPos(Shared::VEC2 vPos);
	bool		Is_Slot0FollowsDummy() const	{ return m_bSlot0FollowsDummy; }
	void		Set_Slot0FollowsDummy(bool bOn)	{ m_bSlot0FollowsDummy = bOn; }
	void		Set_HazardDummyShape(float fRadius, float fHeight)	{ m_tHazardDummy.fRadius = fRadius; m_tHazardDummy.fHeight = fHeight; }
	// 미리보기 때림 기록 (한 틱 진행마다 Is_HitByHazard)
	uint32		Get_PreviewHitCount() const		{ return m_iPreviewHitCount; }
	uint32		Get_PreviewLastHitTick() const	{ return m_iPreviewLastHitTick; }
	// 방 이벤트로 만든 장판 목록과, 그 경과 기준 틱 (마지막으로 진행한 방 틱)
	const std::vector<TOOL_HAZARD>&	Get_ToolHazards() const	{ return m_vecToolHazards; }
	uint32		Get_ToolHazardElapsed(const TOOL_HAZARD& tHazard) const;
	size_t		Get_ToolHazardLiveCount() const;	// 취소 흐려짐 중인 것은 뺀다 (방 목록 수와 비교용)
	size_t		Get_RoomHazardCount() const		{ return m_pRoom ? m_pRoom->Get_Hazards().size() : 0; }
	uint32		Get_RoomHitCount() const		{ return m_iRoomHitCount; }

	// ---- tool-hazard 6단계: 줍기 물체 + 피우 기믹 ----
	const Shared::CPickupTable*	Get_PickupTable() const	{ return m_optPickupTable ? &*m_optPickupTable : nullptr; }
	const std::string&	Get_PickupTableError() const	{ return m_strPickupTableError; }
	const std::vector<TOOL_PICKUP>&	Get_ToolPickups() const	{ return m_vecToolPickups; }
	uint32		Get_ToolPickupElapsed(const TOOL_PICKUP& tPickup) const;
	size_t		Get_RoomPickupCount() const		{ return m_pRoom ? m_pRoom->Get_Pickups().size() : 0; }
	// 더미 자동 줍기: 켜면 매 틱 참가 슬롯 위치로 Is_TouchingPickup → 겹친 첫 물체 ID를 그 슬롯 입력에 넣는다
	bool		Is_AutoPickup() const			{ return m_bAutoPickup; }
	void		Set_AutoPickup(bool bOn)		{ m_bAutoPickup = bOn; }
	// 피우 기믹 (다음 소환에서 반영)
	bool		Is_PainGimmickOn() const		{ return m_bPainGimmick; }
	void		Set_PainGimmickOn(bool bOn)		{ m_bPainGimmick = bOn; }
	const Shared::PAIN_GIMMICK_DATA&	Get_PainGimmick() const	{ return m_tPainGimmick; }
	void		Set_PainGimmick(const Shared::PAIN_GIMMICK_DATA& tData)	{ m_tPainGimmick = tData; }
	// 표시 값
	const TOOL_SLOT_STATUS&	Get_SlotStatus(uint8 iSlot) const	{ return m_arrSlotStatus[(std::min)(iSlot, static_cast<uint8>(Shared::MAX_PLAYERS - 1))]; }
	uint32		Get_PainGauge() const			{ return m_iPainGauge; }
	uint32		Get_PainGaugeMax() const		{ return m_iPainGaugeMax; }
	const std::optional<Shared::TETHER_TRIAL_DATA>&	Get_TetherTrial() const	{ return m_optTetherTrial; }
	const Shared::TETHER_STATE_EVENT&				Get_TetherState() const	{ return m_tTether; }
	// 툴 가상 시계 연출 (구슬 튀어나옴)
	void		Update_PickupFlight(float fTimeDelta);

	// ---- 보스 데이터 파일 적용 (보스 데이터 창) ----
	// 데이터 파일 묶음(장판·줍기 프리셋, 선택 항목, 실행용 패턴, 기믹, 수치)을 시뮬레이션 편집본에 넣고 표·선택기·방을 다시 만든다.
	// 소환하면 2단계에서 변환한 시간표가 같은 ID 의 패턴을 덮어쓰고, 나머지는 이 패턴들을 쓴다 ([임시] 시간표 대신)
	void		Apply_BossData(const std::vector<Shared::HAZARD_PRESET>& vecHazards, const std::vector<Shared::PICKUP_PRESET>& vecPickups,
							   const Shared::BOSS_DATA& tBoss);
	size_t		Get_DataPatternCount() const	{ return m_vecDataPatterns.size(); }

	// ---- 항목 편집 ----
	// 편집본은 "다시 만들기" 전까지 선택기에 반영되지 않는다
	const std::vector<Shared::PATTERN_ENTRY>&	Get_EditEntries() const	{ return m_vecEditEntries; }
	void		Modify_EditEntries(const std::function<void(std::vector<Shared::PATTERN_ENTRY>&)>& fnModify);
	void		Restore_DefaultEntries();
	bool		Is_EditDirty() const		{ return m_bEditDirty; }

	// 편집본으로 CPatternSelector::Create. 성공하면 집계를 지우고 난수를 시드로 다시 만든다.
	// 실패하면 이전 선택기는 버리고 오류를 남긴다 (편집본과 다른 선택기로 실행되지 않게)
	bool		Rebuild_Selector();
	bool		Has_Selector() const		{ return m_optSelector.has_value(); }
	const std::string&	Get_BuildError() const	{ return m_strBuildError; }
	// 지금 선택기를 만든 항목 (결과 표시용. 인덱스가 선택기 인덱스와 같다)
	const std::vector<Shared::PATTERN_ENTRY>&	Get_BuiltEntries() const	{ return m_vecBuiltEntries; }

	// ---- 문맥·시드 (N회 동안 고정) ----
	const Shared::SELECT_CONTEXT&	Get_Context() const		{ return m_tContext; }
	void		Set_Context(const Shared::SELECT_CONTEXT& tContext)	{ m_tContext = tContext; }
	uint32		Get_Seed() const			{ return m_iSeed; }
	void		Set_Seed(uint32 iSeed)		{ m_iSeed = iSeed; }

	// ---- 실행 ----
	// 선택기·난수 상태를 이어서 iCount회 선택한다
	void		Run_Select(uint32 iCount);
	// 선택기를 처음 상태로, 난수를 시드로 되돌리고 집계를 지운 뒤 iCount회 (같은 시드 = 같은 결과)
	void		Reset_AndRun(uint32 iCount);

	const BOSS_SELECT_STATS&	Get_Stats() const	{ return m_tStats; }
	// "한 번만" 항목 중 2회 이상 나온 항목 수
	uint32		Count_OnceRepeated() const;

	// ---- 2단계: 타임라인 ----
	// 편집본은 "변환" 전까지 실행기에 반영되지 않는다
	const Shared::PATTERN_DATA&	Get_EditTimeline() const	{ return m_tEditTimeline; }
	void		Modify_EditTimeline(const std::function<void(Shared::PATTERN_DATA&)>& fnModify);
	void		Restore_DefaultTimeline();
	// 이동 예시 시간표 (작업 문서 5단계 표). 불러오면 편집본이 바뀐다 (변환은 사용자가 누른다)
	static size_t		Get_TimelineExampleCount();
	static const char*	Get_TimelineExampleName(size_t iIndex);
	void		Load_TimelineExample(size_t iIndex);
	bool		Is_TimelineDirty() const	{ return m_bTimelineDirty; }
	uint32		Get_TickMs() const			{ return m_iTickMs; }
	void		Set_TickMs(uint32 iTickMs);	// 바꾸면 다시 변환해야 한다 (dirty)

	// 편집본을 Compile_Pattern. 실행기를 멈추고 진행 기록을 지운다.
	// 실패하면 이전 변환 결과도 버린다 (편집본과 다른 시간표로 진행되지 않게)
	bool		Compile_Timeline();
	const std::optional<Shared::COMPILED_PATTERN>&	Get_Compiled() const	{ return m_optCompiled; }
	const std::string&	Get_CompileError() const	{ return m_strCompileError; }

	// 지금 틱에서 시작하고 경과 0틱의 액션을 바로 꺼낸다
	void		Start_Timeline();
	// 지금 틱을 1 올리고 그 틱에 꺼낼 액션을 꺼낸다
	void		Step_Timeline();
	// 멈추고 지금 틱·기록을 0으로
	void		Rewind_Timeline();
	void		Set_TimelinePlaying(bool bPlaying);
	bool		Is_TimelinePlaying() const	{ return m_bTimelinePlaying; }
	// 재생 중이면 틱 길이(ms)마다 Step. 끝나면 스스로 멈춘다
	void		Update_Timeline(float fTimeDelta);

	bool		Is_TimelineRunning() const	{ return m_tRunner.Is_Running(); }
	bool		Is_TimelineFinished() const	{ return m_tRunner.Is_Finished(m_iTimelineNowTick); }
	uint32		Get_TimelineNowTick() const	{ return m_iTimelineNowTick; }
	uint32		Get_TimelineElapsed() const	{ return m_iTimelineNowTick - m_iTimelineStartTick; }
	// 꺼낸 액션 수. 변환 결과는 틱 순으로 정렬되어 있어 앞에서부터 이만큼이 꺼낸 것이다
	size_t		Get_TimelinePoppedCount() const	{ return m_vecTimelineLog.size(); }
	const std::vector<BOSS_TIMELINE_LOG>&	Get_TimelineLog() const	{ return m_vecTimelineLog; }

	// ---- 3단계: 방 이벤트 로그 ----
	uint32		Get_RoomTickMs() const		{ return m_iRoomTickMs; }
	void		Set_RoomTickMs(uint32 iTickMs)	{ m_iRoomTickMs = iTickMs; }	// "방 만들기"에서 반영
	uint32		Get_RoomSeed() const		{ return m_iRoomSeed; }
	void		Set_RoomSeed(uint32 iSeed)	{ m_iRoomSeed = iSeed; }			// 같음

	// 틱 길이·시드로 CRoom::Create. 기록과 슬롯 표시를 지운다. 실패하면 이전 방도 버린다
	bool		Create_Room();
	bool		Has_Room() const			{ return nullptr != m_pRoom; }
	const std::string&	Get_RoomError() const	{ return m_strRoomError; }
	uint32		Get_RoomTick() const		{ return m_pRoom ? m_pRoom->Get_Tick() : 0; }

	void		Join_RoomPlayer(uint8 iSlot);
	void		Leave_RoomPlayer(uint8 iSlot);
	// 정확히 1틱
	void		Step_Room();
	void		Set_RoomPlaying(bool bPlaying)	{ m_bRoomPlaying = bPlaying && Has_Room(); m_fRoomAcc = 0.f; }
	bool		Is_RoomPlaying() const			{ return m_bRoomPlaying; }
	// 재생 중이면 틱 길이(ms)마다 Step_Room
	void		Update_Room(float fTimeDelta);

	// 슬롯 참가 여부 (방이 공개하지 않아 꺼낸 이벤트로 툴이 기록한다)
	bool		Is_SlotJoined(uint8 iSlot) const	{ return iSlot < Shared::MAX_PLAYERS && m_arrSlotJoined[iSlot]; }
	const std::vector<BOSS_ROOM_LOG>&	Get_RoomLog() const	{ return m_vecRoomLog; }
	void		Clear_RoomLog()				{ m_vecRoomLog.clear(); }

	// ---- 4단계: 보스 ----
	const BOSS_SPAWN_DESC&	Get_BossDesc() const	{ return m_tBossDesc; }
	void		Set_BossDesc(const BOSS_SPAWN_DESC& tDesc)	{ m_tBossDesc = tDesc; }	// 다음 소환에서 반영

	// 지금 방에 보스 소환. 방에 이미 보스가 있으면 실패 (방은 보스를 하나만 받는다)
	bool		Spawn_Boss();
	// 방을 다시 만들고(참가 중이던 슬롯은 다시 참가) 보스 소환. 같은 시드 = 같은 진행
	bool		Respawn_Boss();
	bool		Has_Boss() const				{ return m_pRoom && m_pRoom->Get_Boss(); }
	const Shared::CBoss*	Get_Boss() const	{ return m_pRoom ? m_pRoom->Get_Boss() : nullptr; }
	const std::string&	Get_BossError() const	{ return m_strBossError; }
	// 마지막 소환에서 툴이 [임시] 시간표를 만들어 넣은 패턴 ID
	const std::vector<std::string>&	Get_PlaceholderIDs() const	{ return m_vecPlaceholderIDs; }
	// 툴 테스트용 HP (CBoss::Set_Hp). 비율 × 소환 때 최대 HP
	void		Set_BossHpRatio(float fRatio);

	// 단일 패턴 검사 모드: 켜면 다음 소환에서 선택 항목을 하나만 쓴다
	// (2단계에서 마지막으로 변환한 시간표의 ID, 강, 가중치 1, 조건 없음 → 같은 패턴만 반복)
	bool		Is_SinglePatternMode() const		{ return m_bSinglePatternMode; }
	void		Set_SinglePatternMode(bool bOn)		{ m_bSinglePatternMode = bOn; }

	// 5단계: 장면 그리기용. 소환 때의 발밑 크기·접근 거리 (보스가 공개하지 않아 소환 때 값을 둔다)
	Shared::VEC2	Get_SpawnedFootSize() const		{ return m_vSpawnedFootSize; }
	float		Get_SpawnedApproachDist() const		{ return m_fSpawnedApproachDist; }
	// 보스 위치 기록 (방 Step마다 Get_Pos, 순간이동은 꺼낸 BOSS_TELEPORTED_EVENT로). 오래된 것부터
	const std::deque<BOSS_TRAIL_POINT>&	Get_BossTrail() const	{ return m_deqBossTrail; }

	// 플레이어 바닥 위치 (Set_PlayerInput으로 방에 넣는다. 참가 중일 때만 방이 받는다)
	Shared::VEC2	Get_PlayerPos(uint8 iSlot) const	{ return iSlot < Shared::MAX_PLAYERS ? m_arrPlayerPos[iSlot] : Shared::VEC2{}; }
	void		Set_PlayerPos(uint8 iSlot, Shared::VEC2 vPos);

	// 꺼낸 보스 이벤트로 툴이 기록하는 진행 (CBoss가 공개하지 않는다)
	const std::optional<std::string>&	Get_CurrentPatternID() const	{ return m_optCurrentPattern; }
	// 마지막 보스 Step 기준 경과 틱 (방 Step은 보스 Step 뒤에 틱을 올린다)
	uint32		Get_PatternElapsed() const		{ return Elapsed_Since(m_iPatternStartTick); }
	uint32		Get_RepositionElapsed() const	{ return Elapsed_Since(m_iRepositionStartTick); }

private:
	// 선택기를 처음 상태로: m_vecBuiltEntries로 다시 만든다.
	// CPatternSelector::Reset은 선언만 있고 정의가 없어 부를 수 없다 (정의되면 그것으로 바꾼다)
	bool		Recreate_Selector(const std::vector<Shared::PATTERN_ENTRY>& vecEntries);
	void		Clear_Stats();
	void		Record_Select(const std::optional<size_t>& optIndex);
	// 실행기에서 지금 틱까지의 액션을 꺼내 기록에 쌓는다
	void		Pop_TimelineActions();
	// 방에 쌓인 이벤트를 꺼내 기록에 쌓는다 (참가/퇴장·틱 진행 직후에 부른다)
	void		Drain_RoomEvents();
	// 1단계 항목 + 2단계 변환한 시간표 + [임시] 시간표로 보스 데이터를 묶는다
	bool		Build_BossData(Shared::BOSS_DATA& tOut);
	void		Apply_PlayerInput(uint8 iSlot);
	void		Clear_BossTracking();
	void		Push_BossTrail(Shared::VEC2 vPos, bool bTeleported);
	// 편집본으로 표만 만든다 (방은 건드리지 않는다. 부르는 쪽이 방을 먼저 없앤다)
	void		Build_HazardTableOnly();
	void		Rebuild_HazardGeometry();
	// 방 한 틱 뒤: 툴 목록으로 때림 판정 → 로그, 끝난 장판 제거 (방의 Update_Hazards와 같은 경과)
	void		Update_ToolHazardsAfterStep();
	void		Update_ToolHazardFade(float fTimeDelta);
	// 6단계: 참가 슬롯마다 겹친 첫 물체를 줍기 신청에 넣는다 (방 Step 직전)
	void		Claim_TouchingPickups();
	// 추적 장판의 이번 틱 대상 위치 (Player = 그 슬롯 플레이어, Boss = 보스, 없으면 지금 중심)
	Shared::VEC2	Get_TrackTargetPos(const TOOL_HAZARD& tHazard) const;
	uint32		Elapsed_Since(uint32 iStartTick) const;

private:
	Shared::CConditionRegistry				m_tRegistry;
	std::vector<Shared::PATTERN_ENTRY>		m_vecEditEntries;
	std::vector<Shared::PATTERN_ENTRY>		m_vecBuiltEntries;
	bool									m_bEditDirty{ false };
	std::optional<Shared::CPatternSelector>	m_optSelector;
	std::string								m_strBuildError;

	Shared::SELECT_CONTEXT					m_tContext{ 1.f, 0, 150.f };
	uint32									m_iSeed{ 12345 };
	std::mt19937							m_tRng;
	BOSS_SELECT_STATS						m_tStats;

	// 2단계: 타임라인. 실행기는 m_optCompiled를 포인터로 들고 있으므로 다시 변환하기 전에 반드시 Stop
	Shared::PATTERN_DATA					m_tEditTimeline;
	bool									m_bTimelineDirty{ false };
	uint32									m_iTickMs{ 33 };				// 30틱
	std::optional<Shared::COMPILED_PATTERN>	m_optCompiled;
	std::optional<Shared::PATTERN_DATA>		m_optCompiledSource;		// 마지막으로 변환에 성공한 편집본 (4단계 보스 데이터용)
	std::string								m_strCompileError;
	Shared::CTimelineRunner					m_tRunner;
	uint32									m_iTimelineNowTick{ 0 };
	uint32									m_iTimelineStartTick{ 0 };	// 실행기 시작 틱 (실행기가 공개하지 않아 따로 둔다)
	bool									m_bTimelinePlaying{ false };
	float									m_fTimelineAcc{ 0.f };		// 재생 시간 누적 (초)
	std::vector<BOSS_TIMELINE_LOG>			m_vecTimelineLog;

	// tool-hazard: 장판 표. 방·보스가 표 안의 프리셋을 포인터로 들고 있으므로 m_pRoom보다 먼저 선언한다 (더 오래 산다)
	std::vector<Shared::HAZARD_PRESET>		m_vecHazardPresets;
	bool									m_bHazardPresetsDirty{ false };
	std::optional<Shared::CHazardTable>		m_optHazardTable;
	std::string								m_strHazardTableError;
	uint32									m_iHazardTableTickMs{ 33 };	// 표를 만든 틱 길이 (방 틱 길이와 같아야 한다)
	size_t									m_iHazardPreset{ 0 };
	Shared::VEC2							m_vHazardPos{ 300.f, 150.f };
	Shared::VEC2							m_vHazardTarget{ 450.f, 200.f };
	std::optional<Shared::HAZARD_GEOMETRY>	m_optHazardGeometry;
	std::string								m_strHazardGeometryError;
	uint32									m_iHazardElapsed{ 0 };
	bool									m_bHazardPlaying{ false };
	float									m_fHazardAcc{ 0.f };
	Shared::HAZARD_TARGET					m_tHazardDummy{ {}, 10.f, 0.f };
	uint32									m_iPreviewHitCount{ 0 };
	uint32									m_iPreviewLastHitTick{ 0 };
	std::vector<TOOL_HAZARD>				m_vecToolHazards;
	uint32									m_iLastRoomStepTick{ 0 };	// 마지막 Step의 틱 (경과 기준)
	uint32									m_iRoomHitCount{ 0 };
	bool									m_bSlot0FollowsDummy{ false };

	// 6단계: 줍기 표 (툴 기본값 blood_orb 하나, 보스 데이터를 적용하면 그 프리셋). 방·보스가 표 안을 빌려 쓰므로 m_pRoom보다 먼저 선언한다
	std::vector<Shared::PICKUP_PRESET>		m_vecPickupPresets;
	std::optional<Shared::CPickupTable>		m_optPickupTable;
	std::string								m_strPickupTableError;
	std::vector<TOOL_PICKUP>				m_vecToolPickups;
	std::array<uint32, Shared::MAX_PLAYERS>	m_arrPickupClaim{};			// 슬롯별 줍기 신청 ID (0 = 없음)
	bool									m_bAutoPickup{ true };
	bool									m_bPainGimmick{ false };
	Shared::PAIN_GIMMICK_DATA				m_tPainGimmick{ 1000, 6000, 0, 10.f, "blood_orb", 40.f, 90.f, 3, 0.5f, 5000, 20 };
	std::array<TOOL_SLOT_STATUS, Shared::MAX_PLAYERS>	m_arrSlotStatus{};
	uint32									m_iPainGauge{ 0 };
	uint32									m_iPainGaugeMax{ 0 };
	std::vector<Shared::AMBIENT_SPAWN_DATA>	m_vecAmbientSpawns;			// 보스 데이터 파일 (Apply_BossData). 소환할 때 그대로
	std::optional<Shared::TETHER_TRIAL_DATA>	m_optTetherTrial;
	Shared::TETHER_STATE_EVENT				m_tTether{};				// 줄기 끊기 마지막 상태 (그리기)

	// 3단계: 방
	const Shared::CTileGrid*				m_pGrid{ nullptr };			// 빌린 것
	uint32									m_iRoomTickMs{ 33 };
	uint32									m_iRoomSeed{ 12345 };
	std::unique_ptr<Shared::CRoom>			m_pRoom;
	std::string								m_strRoomError;
	bool									m_bRoomPlaying{ false };
	float									m_fRoomAcc{ 0.f };
	std::array<bool, Shared::MAX_PLAYERS>	m_arrSlotJoined{};
	std::vector<BOSS_ROOM_LOG>				m_vecRoomLog;
	std::vector<Shared::ROOM_EVENT>			m_vecDrainBuffer;			// Drain_Events에 넘기는 빈 버퍼 (매번 할당하지 않게)

	// 4단계: 보스
	BOSS_SPAWN_DESC							m_tBossDesc;
	float									m_fSpawnedMaxHp{ 0.f };
	// [임시] HP 슬라이더용. CRoom::Get_Boss()가 const라 Set_Hp를 부를 수 없어, 소환 직전 unique_ptr에서 꺼낸 날 포인터를 둔다.
	// 방이 보스를 바꾸지 않으므로 방이 살아 있는 동안 유효. 방을 다시 만들면 버린다 (작업 문서 SharedLib 요청)
	Shared::CBoss*							m_pBossForHp{ nullptr };
	std::string								m_strBossError;
	std::vector<std::string>				m_vecPlaceholderIDs;
	std::vector<Shared::PATTERN_DATA>		m_vecDataPatterns;			// 보스 데이터 파일에서 만든 실행용 패턴 (Apply_BossData)
	std::array<Shared::VEC2, Shared::MAX_PLAYERS>	m_arrPlayerPos{ Shared::VEC2{ 450.f, 150.f }, Shared::VEC2{ 700.f, 150.f } };
	std::optional<std::string>				m_optCurrentPattern;
	uint32									m_iPatternStartTick{ 0 };
	uint32									m_iRepositionStartTick{ 0 };

	// 5단계: 보스 이동
	static constexpr size_t					TRAIL_MAX = 300;			// 궤적 점 수 (틱마다 하나 + 순간이동)
	bool									m_bSinglePatternMode{ false };
	Shared::VEC2							m_vSpawnedFootSize{};
	float									m_fSpawnedApproachDist{ 0.f };
	std::deque<BOSS_TRAIL_POINT>			m_deqBossTrail;
};

NS_END
