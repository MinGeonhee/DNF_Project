#include "pch.h"
#include "CRoom.h"

NS_BEGIN(Shared)

namespace
{
	struct REQUEST_HANDLING
	{
		CRoom& room;
		void operator()(const HAZARD_SPAWN_REQUEST& tSpawn) {
			room.Spawn_Hazard(tSpawn);
		}
		void operator()(const HAZARD_CANCEL_REQUEST& tCancel) {
			room.Cancel_HazardsByOwner(tCancel.iOwnerRunId);
		}
		void operator()(const PICKUP_SPAWN_REQUEST& tSpawn) {
			room.Spawn_Pickup(tSpawn, true);
		}
		void operator()(const PICKUP_CANCEL_REQUEST& tCancel) {
			room.Cancel_PickupsByTag(tCancel.iTagMin, tCancel.iTagMax);
		}
	};
}
std::unique_ptr<CRoom> CRoom::Create(const ROOM_DESC& tDesc, std::string* pOutError)
{
	if (!tDesc.pGrid)
	{
		if (pOutError)
			*pOutError = "CRoom::Create Failed, grid was nullptr";
		return nullptr;
	}

	if (tDesc.iTickMs == 0)
	{
		if (pOutError)
			*pOutError = "CRoom::Create Failed, Tick(ms) was 0";
		return nullptr;
	}

	std::unique_ptr<CRoom> pRoom = std::unique_ptr<CRoom>(new CRoom());
	pRoom->m_tDesc = tDesc;
	pRoom->m_rng = std::mt19937(tDesc.iSeed);
	pRoom->m_iClaimGraceTicks = Ms_To_Ticks(tDesc.iClaimGraceMs, tDesc.iTickMs);
	return pRoom;
}

void CRoom::Step()
{
	// 입력 → 보스 판단 → 오브젝트 갱신 순서
	Process_PickupClaims();
	Process_BossDamage();

	if (m_pBoss != nullptr)
	{
		BOSS_STEP_INPUT input = { m_iTick, &m_arrJoined, &m_arrInputs, m_tDesc.pGrid, &m_vecBossNotices };
		m_vecBossEvents.clear();
		m_vecBossRequests.clear();
		m_pBoss->Step(input, m_rng, m_vecBossEvents, m_vecBossRequests);
		for (auto& event : m_vecBossEvents)
			Push_Event(std::move(event));
		for (auto& request : m_vecBossRequests)
			Handle_BossRequest(request);
	}
	// 보스가 읽었다 (보스가 없으면 버린다). 아래 Update_Pickups의 알림은 다음 Step에 간다
	m_vecBossNotices.clear();

	Update_Hazards();
	Update_Pickups();
	++m_iTick;
}

bool CRoom::Join_Player(uint8_t iSlot)
{
	if (iSlot >= MAX_PLAYERS || m_arrJoined[iSlot])
		return false;

	m_arrJoined[iSlot] = true;
	m_arrInputs[iSlot] = {};
	m_arrDamageApplied[iSlot] = 0;          // 새 접속자는 누적을 0부터 보낸다
	Push_Event(PLAYER_JOINED_EVENT{ iSlot });
	return true;
}

void CRoom::Leave_Player(uint8_t iSlot)
{
	if (iSlot >= MAX_PLAYERS || m_arrJoined[iSlot] == false)
		return;

	m_arrJoined[iSlot] = false;
	m_arrInputs[iSlot] = {};
	Push_Event(PLAYER_LEFT_EVENT{ iSlot });
}

void CRoom::Set_PlayerInput(uint8_t iSlot, const PLAYER_INPUT& tInput)
{
	if (iSlot >= MAX_PLAYERS || m_arrJoined[iSlot] == false)
		return;

	m_arrInputs[iSlot] = tInput;
}

bool CRoom::Spawn_Boss(std::unique_ptr<CBoss> pBoss)
{
	if (m_pBoss || pBoss == nullptr)
		return false;

	m_pBoss = std::move(pBoss);
	return true;
}

std::optional<uint32_t> CRoom::Spawn_Hazard(const HAZARD_SPAWN_REQUEST& tRequest)
{
	if (m_tDesc.pHazards == nullptr)
	{
		Push_Event(LOG_EVENT{ "hazard skipped, no table. preset: " + tRequest.strPresetId });
		return std::nullopt;
	}

	const COMPILED_HAZARD* pHazard = m_tDesc.pHazards->Find(tRequest.strPresetId);
	if (pHazard == nullptr)
	{
		Push_Event(LOG_EVENT{ "hazard skipped, unknown preset: " + tRequest.strPresetId });
		return std::nullopt;
	}

	std::optional<HAZARD_GEOMETRY> tGeometry = Build_HazardGeometry(pHazard->tData, tRequest.vPos, tRequest.vTarget);
	if (tGeometry == std::nullopt)
	{
		Push_Event(LOG_EVENT{ "hazard skipped, invalid placement. preset: " + tRequest.strPresetId });
		return std::nullopt;
	}

	HAZARD_INSTANCE instance{};
	instance.iId = m_iNextHazardId++;
	instance.pPreset = pHazard;
	instance.tGeometry = *tGeometry;
	instance.iStartTick = m_iTick;
	instance.iVisibleMask = tRequest.iVisibleMask;
	instance.iOwnerRunId = tRequest.iOwnerRunId;
	m_vecHazards.push_back(instance);
	HAZARD_SPAWNED_EVENT event{};
	event.iId = instance.iId;
	event.strPresetId = tRequest.strPresetId;
	event.tGeometry = *tGeometry;
	event.iVisibleMask = instance.iVisibleMask;
	event.eTrack = tRequest.eTrack;
	event.iTrackSlot = tRequest.iTrackSlot;
	event.vSourcePos = tRequest.vSourcePos;
	event.fSourceHeight = tRequest.fSourceHeight;
	Push_Event(std::move(event));
	return instance.iId;
}

void CRoom::Cancel_HazardsByOwner(uint32_t iOwnerRunId)
{
	if (iOwnerRunId == 0)
		return;
	for (const HAZARD_INSTANCE& hazard : m_vecHazards)
	{
		if (hazard.iOwnerRunId == iOwnerRunId)
			Push_Event(HAZARD_CANCELLED_EVENT{ hazard.iId });
	}

	std::erase_if(m_vecHazards, [iOwnerRunId](const HAZARD_INSTANCE& hazard)->bool
		{
			return hazard.iOwnerRunId == iOwnerRunId;
		});
}

void CRoom::Handle_BossRequest(const BOSS_REQUEST& tRequest)
{
	std::visit(REQUEST_HANDLING{*this}, tRequest);
}

std::optional<uint32_t> CRoom::Spawn_Pickup(const PICKUP_SPAWN_REQUEST& tRequest, bool bFromBoss)
{
	if (m_tDesc.pPickups == nullptr)
	{
		Push_Event(LOG_EVENT{ "pickup skipped, no table. preset: " + tRequest.strPresetId });
		return std::nullopt;
	}

	const COMPILED_PICKUP* pPickup = m_tDesc.pPickups->Find(tRequest.strPresetId);
	if (pPickup == nullptr)
	{
		Push_Event(LOG_EVENT{ "pickup skipped, unknown preset: " + tRequest.strPresetId });
		return std::nullopt;
	}

	PICKUP_INSTANCE instance{};
	instance.iId = m_iNextPickupId++;
	instance.pPreset = pPickup;
	instance.vPos = tRequest.vPos;
	instance.iStartTick = m_iTick;
	instance.iVisibleMask = tRequest.iVisibleMask;
	instance.iTag = tRequest.iTag;
	instance.bFromBoss = bFromBoss;
	m_vecPickups.push_back(instance);

	PICKUP_SPAWNED_EVENT event{};
	event.iId = instance.iId;
	event.strPresetId = tRequest.strPresetId;
	event.vPos = tRequest.vPos;
	event.iSourceSlot = tRequest.iSourceSlot;
	event.iVisibleMask = tRequest.iVisibleMask;
	Push_Event(std::move(event));
	return instance.iId;
}

bool CRoom::Try_Pickup(uint8_t iSlot, uint32_t iPickupId, uint32_t iClaimTick)
{
	if (iSlot >= MAX_PLAYERS || m_arrJoined[iSlot] == false || iPickupId == 0)
		return false;

	auto itr = std::find_if(m_vecPickups.begin(), m_vecPickups.end(),
		[iPickupId](const PICKUP_INSTANCE& pickup) { return pickup.iId == iPickupId; });
	if (itr == m_vecPickups.end())
		return false;           // 이미 누가 가졌거나 사라짐. 신청 변수가 계속 오므로 조용히 무시

	if ((itr->iVisibleMask & (1u << iSlot)) == 0)
		return false;

	// 도착 시각이 아니라 신청 틱으로 판단 (D37)
	const uint32_t iLifeTicks = itr->pPreset->iLifeTicks;
	if (iLifeTicks > 0 && iClaimTick >= itr->iStartTick + iLifeTicks)
		return false;

	Push_Event(PICKUP_TAKEN_EVENT{ itr->iId, iSlot });
	if (itr->bFromBoss)
		m_vecBossNotices.push_back(PICKUP_TAKEN_NOTICE{ itr->iTag, itr->iId, iSlot });

	m_vecPickups.erase(itr);
	return true;
}

void CRoom::Process_BossDamage()
{
	for (uint8_t iSlot = 0; iSlot < MAX_PLAYERS; ++iSlot)
	{
		if (m_arrJoined[iSlot] == false)
			continue;

		const uint32_t iTotal = m_arrInputs[iSlot].iBossDamageTotal;
		if (iTotal <= m_arrDamageApplied[iSlot])
			continue;           // 줄어든 값(재접속 등)은 무시. 늘어난 만큼만

		const uint32_t iDelta = iTotal - m_arrDamageApplied[iSlot];
		m_arrDamageApplied[iSlot] = iTotal;
		if (m_pBoss)
			m_pBoss->Apply_Damage(static_cast<float>(iDelta));
	}
}

void CRoom::Process_PickupClaims()
{
	for (uint8_t iSlot = 0; iSlot < MAX_PLAYERS; ++iSlot)
	{
		if (m_arrJoined[iSlot] == false)
			continue;

		const PLAYER_INPUT& tInput = m_arrInputs[iSlot];
		if (tInput.iPickupClaimId != 0)
			Try_Pickup(iSlot, tInput.iPickupClaimId, tInput.iInputTick);
	}
}

void CRoom::Cancel_PickupsByTag(uint32_t iTagMin, uint32_t iTagMax)
{
	std::erase_if(m_vecPickups, [&](const PICKUP_INSTANCE& tPickup)
		{
			if (tPickup.bFromBoss == false || tPickup.iTag < iTagMin || tPickup.iTag > iTagMax)
				return false;
			Push_Event(PICKUP_EXPIRED_EVENT{ tPickup.iId });
			return true;
		});
}

void CRoom::Update_Pickups()
{
	for (auto itr = m_vecPickups.begin(); itr != m_vecPickups.end();)
	{
		const uint32_t iLifeTicks = itr->pPreset->iLifeTicks;
		if (iLifeTicks == 0 || m_iTick < itr->iStartTick + iLifeTicks + m_iClaimGraceTicks)
		{
			++itr;
			continue;
		}

		Push_Event(PICKUP_EXPIRED_EVENT{ itr->iId });
		if (itr->bFromBoss)
			m_vecBossNotices.push_back(PICKUP_EXPIRED_NOTICE{ itr->iTag, itr->iId });
		itr = m_vecPickups.erase(itr);
	}
}

void CRoom::Update_Hazards()
{
	std::erase_if(m_vecHazards, [this](const HAZARD_INSTANCE& hazard)->bool
		{
			return Get_HazardPhase(*hazard.pPreset, m_iTick - hazard.iStartTick) == HAZARD_PHASE::Finished;
		});
}

NS_END