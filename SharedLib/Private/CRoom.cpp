#include "pch.h"
#include "CRoom.h"

NS_BEGIN(Shared)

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
		m_pBoss->Step(input, m_rng, m_vecBossEvents);
		for (auto& event : m_vecBossEvents)
			Push_Event(std::move(event));
	}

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

NS_END