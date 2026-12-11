#pragma once
#include <cstdint>
#include <memory>
#include <vector>
#include <array>
#include <random>
#include "RoomEvent.h"
#include "CTileGrid.h"
#include "SharedMath.h"

NS_BEGIN(Shared)

// 플레이어 늘어난다면 바꿔야함
constexpr uint8_t MAX_PLAYERS = 2;
constexpr uint8_t INVALID_SLOT = 0xFF;

#pragma region Struct
struct ROOM_DESC
{
	// 30Tick = 33;
	uint32_t iTickMs{ 0 };
	uint32_t iSeed{ 0 };
	// 소유X
	const CTileGrid* pGrid{ nullptr };
};

// 호스트가 매 틱 넣어 주는 값
struct PLAYER_INPUT
{
	VEC2 vFloorPos{};
	float fHeight{ 0.f };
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

	uint32_t Get_Tick() const { return m_iTick; }

	// 데이터는 ms 단위
	// 실수 변환없이 올림 처리 정수로(iMs + m_tDesc.iTickMs - 1)
	uint32_t Ms_To_Ticks(uint32_t iMs) const {
		return (iMs + m_tDesc.iTickMs - 1) / m_tDesc.iTickMs;
	}
private:
	void Push_Event(ROOM_EVENT_DATA&& data) {
		m_vecEvents.push_back(ROOM_EVENT{ m_iTick, std::move(data) });
	}
};

NS_END