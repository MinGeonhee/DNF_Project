#pragma once
#include <cstdint>
#include <string>
#include <variant>
#include "HazardData.h"
#include "RoomTypes.h"
#include "BossTypes.h"
#include "SharedMath.h"

NS_BEGIN(Shared)

struct PATTERN_STARTED_EVENT
{
	std::string strPatternID;
};

struct PATTERN_ENDED_EVENT
{
	std::string strPatternID;
};

struct PLAYER_JOINED_EVENT
{
	uint8_t iSlot{ 0 };
};

struct PLAYER_LEFT_EVENT
{
	uint8_t iSlot{ 0 };
};

// 툴 전용, 서버 호스트는 이 이벤트는 무시 처리
struct LOG_EVENT
{
	std::string strText;
};

struct BOSS_STATE_CHANGED_EVENT
{
	BOSS_STATE ePrev;
	BOSS_STATE eNext;
};

struct BOSS_TELEPORTED_EVENT
{
	VEC2 vPos;
};

struct HAZARD_SPAWNED_EVENT      // 시작 틱 = ROOM_EVENT::iTick. 클라는 받은 순간부터 센다 (D25)
{
	uint32_t        iId{ 0 };
	std::string     strPresetId;     // 시간·대미지·그리기는 클라가 같은 표에서 찾는다
	HAZARD_GEOMETRY tGeometry;       // 판정에 필요한 모양은 다 들어 있다
	uint8_t         iVisibleMask{ 0 };

	// 추적 (D36): 클라가 대상 위치로 tGeometry.vCenter를 갱신하다 iTrackTicks에 고정
	HAZARD_TRACK    eTrack{ HAZARD_TRACK::None };
	uint8_t         iTrackSlot{ INVALID_SLOT };
	// 연출 투사체 출발점
	VEC2            vSourcePos{};
	float           fSourceHeight{ 0.f };
};

struct HAZARD_CANCELLED_EVENT    // 판정 끄고 사라지는 이펙트만 (D18)
{
	uint32_t        iId{ 0 };
};

// 줍기 물체 (D37, D38). 시작 틱 = ROOM_EVENT::iTick. 수명 표시는 클라가 받은 순간부터 센다
struct PICKUP_SPAWNED_EVENT
{
	uint32_t        iId{ 0 };
	std::string     strPresetId;
	VEC2            vPos{};                      // 떨어질 자리
	uint8_t         iSourceSlot{ INVALID_SLOT }; // 이 플레이어 몸에서 튀어나옴 (각 클라 화면의 그 플레이어 위치에서 출발)
	uint8_t         iVisibleMask{ 0 };
};

struct PICKUP_TAKEN_EVENT       // 서버 확정. iSlot 클라가 프리셋 효과를 자기 값에 반영
{
	uint32_t        iId{ 0 };
	uint8_t         iSlot{ INVALID_SLOT };
};

struct PICKUP_EXPIRED_EVENT     // 아무도 못 주움 (수명 + 신청 여유 시간이 지남)
{
	uint32_t        iId{ 0 };
};

// 기믹 결과. 값 반영은 그 플레이어의 클라가 한다 (HP·상태는 플레이어 자기 변수)
struct PLAYER_DRAINED_EVENT     // HP를 빼앗김 (피우: 일정 시간마다 10%)
{
	uint8_t         iSlot{ INVALID_SLOT };
	float           fHpPercent{ 0.f };
};

struct GIMMICK_GAUGE_EVENT      // 기믹 게이지 UI (피우: "스며드는 고통")
{
	std::string     strGimmickId;
	uint32_t        iValue{ 0 };
	uint32_t        iMax{ 0 };
};

struct PLAYER_DEBUFF_EVENT      // 둔화 + 연타 해제 (피우: 게이지가 다 찼을 때)
{
	uint8_t         iSlotMask{ 0 };
	float           fSlowRatio{ 1.f };          // 이동 속도 배율
	uint32_t        iDurationMs{ 0 };           // 연타를 못 하면 이 시간 뒤 풀림
	uint32_t        iMashCount{ 0 };            // 이만큼 연타하면 해제
};

// 줄기 끊기 기믹 상태 (피우 가혹한 고통). 바뀔 때마다 전부 보낸다. 줄기 각도·X 자리·고정점은 클라가 보스 파일 tetherTrial 로 계산
struct TETHER_STATE_EVENT
{
	bool            isActive{ false };
	VEC2            vOrigin{};                  // 보스 줄기 원점 (화면 평면 = 방 x, 방 y − 높이)
	uint8_t         iLineMask{ 0 };             // 남은 보스 줄기 (비트 = tetherTrial.lines 번호)
	uint8_t         iAnchor{ 0xFF };            // 이번 회차 플레이어 줄기 고정점 번호 (0xFF = 아직 없음)
	uint8_t         iTetherMask{ 0 };           // 줄기가 이어진 플레이어 (슬롯 비트)
	uint8_t         iShieldMask{ 0 };           // 쉴드가 있는 플레이어 (슬롯 비트)
};

struct TETHER_JUDGED_EVENT      // 판정 순간 (전멸기). 즉사 반영은 그 플레이어의 클라가 한다
{
	uint8_t         iCutMask{ 0 };              // 이번에 끊긴 보스 줄기
	uint8_t         iKilledMask{ 0 };           // 쉴드가 없어 즉사한 플레이어
};

#pragma region ROOM EVENT DATA
using ROOM_EVENT_DATA
= std::variant<
	PLAYER_JOINED_EVENT, PLAYER_LEFT_EVENT, LOG_EVENT, PATTERN_STARTED_EVENT,
	PATTERN_ENDED_EVENT, BOSS_STATE_CHANGED_EVENT, BOSS_TELEPORTED_EVENT,
	HAZARD_SPAWNED_EVENT, HAZARD_CANCELLED_EVENT,
	PICKUP_SPAWNED_EVENT, PICKUP_TAKEN_EVENT, PICKUP_EXPIRED_EVENT,
	PLAYER_DRAINED_EVENT, GIMMICK_GAUGE_EVENT, PLAYER_DEBUFF_EVENT,
	TETHER_STATE_EVENT, TETHER_JUDGED_EVENT
>;

#pragma endregion

struct ROOM_EVENT
{
	uint32_t iTick{ 0 };
	ROOM_EVENT_DATA data;
};

NS_END