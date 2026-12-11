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

NS_END