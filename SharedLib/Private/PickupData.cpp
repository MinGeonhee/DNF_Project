#include "pch.h"
#include "PickupData.h"
#include "PatternData.h"

NS_BEGIN(Shared)

bool Is_TouchingPickup(const COMPILED_PICKUP& tPickup, VEC2 vPickupPos, VEC2 vPlayerFloorPos, float fPlayerRadius)
{
	const VEC2 vLocal = To_FloorSpace(vPlayerFloorPos - vPickupPos);
	const float fReach = tPickup.tData.fRadius + fPlayerRadius;
	return vLocal.Dot(vLocal) <= fReach * fReach;
}

std::optional<CPickupTable> CPickupTable::Create(const std::vector<PICKUP_PRESET>& vecPresets, uint32_t iTickMs, std::string* pOutError)
{
	if (iTickMs == 0)
	{
		if (pOutError)
			*pOutError = "CPickupTable::Create Failed, iTickMs was 0";
		return std::nullopt;
	}

	CPickupTable table{};
	for (size_t i = 0; i < vecPresets.size(); ++i)
	{
		const PICKUP_PRESET& preset = vecPresets[i];
		if (preset.strId.empty())
		{
			if (pOutError)
				*pOutError = "CPickupTable::Create Failed, id was empty. index: " + std::to_string(i);
			return std::nullopt;
		}

		if (table.Find(preset.strId))
		{
			if (pOutError)
				*pOutError = "CPickupTable::Create Failed, duplicate id: " + preset.strId;
			return std::nullopt;
		}

		if (preset.fRadius <= 0.f)
		{
			if (pOutError)
				*pOutError = "CPickupTable::Create Failed, radius must be positive. id: " + preset.strId;
			return std::nullopt;
		}

		if (preset.eEffect == PICKUP_EFFECT::HealPercent && preset.fEffectValue <= 0.f)
		{
			if (pOutError)
				*pOutError = "CPickupTable::Create Failed, heal percent must be positive. id: " + preset.strId;
			return std::nullopt;
		}

		COMPILED_PICKUP result{};
		result.tData = preset;
		result.iLifeTicks = Ms_To_Ticks(preset.iLifeMs, iTickMs);
		table.m_umapPresets.emplace(preset.strId, result);
	}

	return table;
}

NS_END
