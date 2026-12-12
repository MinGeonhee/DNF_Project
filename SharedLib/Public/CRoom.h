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
#include "SharedMath.h"

NS_BEGIN(Shared)

#pragma region Struct
struct ROOM_DESC
{
	// 30Tick = 33;
	uint32_t iTickMs{ 0 };
	uint32_t iSeed{ 0 };
	// 소유X
	const CTileGrid* pGrid{ nullptr };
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
private:
	void Push_Event(ROOM_EVENT_DATA&& data) {
		m_vecEvents.push_back(ROOM_EVENT{ m_iTick, std::move(data) });
	}
};

NS_END