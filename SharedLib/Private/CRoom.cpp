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
		void operator()(const HAZARD_CANCEL_REQUEST tCancel) {
			room.Cancel_HazardsByOwner(tCancel.iOwnerRunId);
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
	return pRoom;
}

void CRoom::Step()
{
	if (m_pBoss != nullptr)
	{
		BOSS_STEP_INPUT input = { m_iTick, &m_arrJoined, &m_arrInputs, m_tDesc.pGrid };
		m_vecBossEvents.clear();
		m_vecBossRequests.clear();
		m_pBoss->Step(input, m_rng, m_vecBossEvents, m_vecBossRequests);
		for (auto& event : m_vecBossEvents)
			Push_Event(std::move(event));
		for (auto& request : m_vecBossRequests)
			Handle_BossRequest(request);
	}
	Update_Hazards();
	++m_iTick;
}

bool CRoom::Join_Player(uint8_t iSlot)
{
	if (iSlot >= MAX_PLAYERS || m_arrJoined[iSlot])
		return false;

	m_arrJoined[iSlot] = true;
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
	Push_Event(HAZARD_SPAWNED_EVENT{ instance.iId, tRequest.strPresetId, *tGeometry, instance.iVisibleMask });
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

void CRoom::Update_Hazards()
{
	std::erase_if(m_vecHazards, [this](const HAZARD_INSTANCE& hazard)->bool
		{
			return Get_HazardPhase(*hazard.pPreset, m_iTick - hazard.iStartTick) == HAZARD_PHASE::Finished;
		});
}

NS_END