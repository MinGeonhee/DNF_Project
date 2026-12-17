#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>
#include "FloorSpace.h"
#include "SharedMath.h"

NS_BEGIN(Shared)

// 줍기 물체 (D38). 방이 소유하고 보스·기믹은 요청만 한다. 구슬 종류는 데이터(프리셋), 규칙은 공통
//  - 감지는 클라(자기 위치), 확정은 서버(Try_Pickup) (D37)

// 주운 사람에게 일어나는 일. 값 반영은 그 플레이어의 클라가 한다 (HP 등은 자기 변수)
enum class PICKUP_EFFECT : uint8_t
{
	None,
	HealPercent,    // fEffectValue % 회복
	Barrier,        // 베리어 (잡기 무효 등. 처리는 플레이어 쪽)
};

struct PICKUP_PRESET
{
	std::string     strId;                  // 예: "blood_orb", "barrier_orb"
	float           fRadius{ 0.f };         // 줍는 거리 (정규화 바닥 공간, 장판과 같은 기준)
	uint32_t        iLifeMs{ 0 };           // 0 = 사라지지 않음
	PICKUP_EFFECT   eEffect{ PICKUP_EFFECT::None };
	float           fEffectValue{ 0.f };    // HealPercent면 회복 % (10 = 10%)

	// 그리기
	float           fFloatHeight{ 0.f };    // 공중에 떠 있는 높이
	std::string     strVisualId;            // 떠 있는 동안 반복할 이펙트 (이펙트 표 ID)
	std::string     strEndEffectId;         // 주웠거나 흡수돼 사라질 때 이펙트 (이펙트 표 ID)
};

struct COMPILED_PICKUP
{
	PICKUP_PRESET   tData;
	uint32_t        iLifeTicks{ 0 };        // 0 = 사라지지 않음
};

// 클라·툴의 줍기 감지: 내 바닥 위치가 줍는 거리 안인가. 서버는 부르지 않는다 (D37)
bool Is_TouchingPickup(const COMPILED_PICKUP& tPickup, VEC2 vPickupPos, VEC2 vPlayerFloorPos, float fPlayerRadius);

class CPickupTable
{
public:
	// 실패: iTickMs 0, ID 비어 있음·중복, 반지름 0 이하, HealPercent인데 값 0 이하
	static std::optional<CPickupTable> Create(const std::vector<PICKUP_PRESET>& vecPresets, uint32_t iTickMs, std::string* pOutError = nullptr);

	const COMPILED_PICKUP* Find(const std::string& strId) const {
		auto itr = m_umapPresets.find(strId);
		if (itr == m_umapPresets.end())
			return nullptr;
		return &itr->second;
	}

private:
	std::unordered_map<std::string, COMPILED_PICKUP> m_umapPresets;
};

NS_END
