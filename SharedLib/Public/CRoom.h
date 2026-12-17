#pragma once
#include <cstdint>
#include <memory>
#include <vector>
#include <array>
#include <random>
#include "CBoss.h"
#include "RoomEvent.h"
#include "CTileGrid.h"
#include "RoomTypes.h"
#include "CHazardTable.h"
#include "PickupData.h"
#include "BossRequest.h"
#include "SharedMath.h"

NS_BEGIN(Shared)

#pragma region Struct
struct HAZARD_INSTANCE
{
	uint32_t               iId{ 0 };
	// Table이 방보다 오래 산다 (ROOM_DESC 약속)
	const COMPILED_HAZARD* pPreset{ nullptr };
	HAZARD_GEOMETRY        tGeometry;
	uint32_t               iStartTick{ 0 };
	uint8_t                iVisibleMask{ 0 };
	uint32_t               iOwnerRunId{ 0 };
};

// 줍기 물체 (D38). 방이 소유
struct PICKUP_INSTANCE
{
	uint32_t               iId{ 0 };
	const COMPILED_PICKUP* pPreset{ nullptr };      // 표가 방보다 오래 산다 (ROOM_DESC 약속)
	VEC2                   vPos{};
	uint32_t               iStartTick{ 0 };
	uint8_t                iVisibleMask{ 0 };
	uint32_t               iTag{ 0 };
	bool                   bFromBoss{ false };      // 보스(기믹) 요청으로 생겼으면 결과를 보스에 알린다
};

struct ROOM_DESC
{
	// 30Tick = 33;
	uint32_t iTickMs{ 0 };
	uint32_t iSeed{ 0 };
	// 소유X
	const CTileGrid* pGrid{ nullptr };
	// 없으면 장판 생성 요청을 거부
	const CHazardTable* pHazards{ nullptr };
	// 없으면 줍기 물체 생성 요청을 거부
	const CPickupTable* pPickups{ nullptr };
	// 줍기 신청 여유 (D37): 수명이 끝나도 이만큼은 늦게 도착한 신청을 받는다. 놓침(흡수) 확정도 이만큼 늦어진다
	uint32_t iClaimGraceMs{ 150 };
};
#pragma endregion



class CRoom
{
private:
	ROOM_DESC m_tDesc{};
	uint32_t m_iTick{0};
	std::array<bool, MAX_PLAYERS> m_arrJoined{};
	std::array<PLAYER_INPUT, MAX_PLAYERS> m_arrInputs{};
	std::mt19937 m_rng;
	std::vector<ROOM_EVENT> m_vecEvents;
	std::unique_ptr<CBoss> m_pBoss;
	std::vector<ROOM_EVENT_DATA> m_vecBossEvents;

	// HAZARD
	std::vector<HAZARD_INSTANCE> m_vecHazards;
	// m_vecBossEvents처럼 재사용
	std::vector<BOSS_REQUEST>    m_vecBossRequests;
	// 0 = 없음. 재사용하지 않는다
	uint32_t                     m_iNextHazardId{ 1 };

	// PICKUP
	std::vector<PICKUP_INSTANCE> m_vecPickups;
	uint32_t                     m_iNextPickupId{ 1 };     // 0 = 신청 없음과 같은 값이라 1부터
	uint32_t                     m_iClaimGraceTicks{ 0 };
	// 방 → 보스 알림. 보스 Step에 넘긴 뒤 비운다
	std::vector<BOSS_NOTICE>     m_vecBossNotices;

	// 슬롯별로 이미 반영한 보스 대미지 누적값 (PLAYER_INPUT::iBossDamageTotal)
	std::array<uint32_t, MAX_PLAYERS> m_arrDamageApplied{};

	CRoom() = default;
public:
	static std::unique_ptr<CRoom> Create(const ROOM_DESC& tDesc, std::string* pOutError = nullptr);

	// 정확히 1틱씩 진행
	void Step();
	bool Join_Player(uint8_t iSlot);
	// 끊김 = 제거
	void Leave_Player(uint8_t iSlot);
	void Set_PlayerInput(uint8_t iSlot, const PLAYER_INPUT& tInput);

	void Drain_Events(std::vector<ROOM_EVENT>& vecOut) {
		std::swap(m_vecEvents, vecOut);
		m_vecEvents.clear();
	}

	bool Spawn_Boss(std::unique_ptr<CBoss> pBoss);
	const CBoss* Get_Boss() const { return m_pBoss.get(); }
	uint32_t Get_Tick() const { return m_iTick; }
	uint32_t Get_TickMs() const { return m_tDesc.iTickMs; }
#pragma region about HAZARD
	std::optional<uint32_t>              Spawn_Hazard(const HAZARD_SPAWN_REQUEST& tRequest);   // 성공하면 ID
	void                                 Cancel_HazardsByOwner(uint32_t iOwnerRunId);
	const std::vector<HAZARD_INSTANCE>& Get_Hazards() const { return m_vecHazards; }          // 툴 그리기용
private:
	void    Handle_BossRequest(const BOSS_REQUEST& tRequest);
	void    Update_Hazards();
#pragma endregion
#pragma region about PICKUP
public:
	// 성공하면 ID. bFromBoss는 보스 요청 경로만 true (결과를 보스에 알림)
	std::optional<uint32_t>              Spawn_Pickup(const PICKUP_SPAWN_REQUEST& tRequest, bool bFromBoss = false);
	// 줍기 확정 (D37). 참가 중, 물체가 있음, 보이는 대상, 신청 틱이 수명 안이면 승인 → PICKUP_TAKEN
	//  - 같은 Step 안에서는 슬롯 순서로 처리하므로 낮은 슬롯이 먼저 가진다
	bool                                 Try_Pickup(uint8_t iSlot, uint32_t iPickupId, uint32_t iClaimTick);
	// 보스가 만든 것 중 표시가 [iTagMin, iTagMax] 인 것을 치움 → PICKUP_EXPIRED (보스 알림 없음)
	void                                 Cancel_PickupsByTag(uint32_t iTagMin, uint32_t iTagMax);
	const std::vector<PICKUP_INSTANCE>& Get_Pickups() const { return m_vecPickups; }          // 툴 그리기용
private:
	void    Process_PickupClaims();     // 입력 단계: 참가자의 iPickupClaimId → Try_Pickup
	void    Update_Pickups();           // 수명 + 여유가 지난 것 → PICKUP_EXPIRED
	void    Process_BossDamage();       // 입력 단계: 대미지 누적값의 늘어난 만큼 → CBoss::Apply_Damage
#pragma endregion
private:
	void Push_Event(ROOM_EVENT_DATA&& data) {
		m_vecEvents.push_back(ROOM_EVENT{ m_iTick, std::move(data) });
	}
};

NS_END