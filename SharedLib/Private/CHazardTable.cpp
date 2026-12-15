#include "pch.h"
#include "CHazardTable.h"


NS_BEGIN(Shared)


namespace
{
	std::optional<std::string> Find_PresetShapeError(const HAZARD_PRESET& preset)
	{
		switch (preset.eKind)
		{
			case HAZARD_KIND::Circle:
			{
				if (preset.fRadius <= 0.f)
					return "circle radius must be positive";
			} break;
			case HAZARD_KIND::Ring:
			{
				if (preset.fInnerRadius < 0 || preset.fInnerRadius >= preset.fRadius)
					return "ring inner radius must be in [0, outer)";
			} break;
			case HAZARD_KIND::Box:
			{
				if (preset.vHalfSize.fX <= 0 || preset.vHalfSize.fY <= 0)
					return "box half size must be positive";
			} break;
			case HAZARD_KIND::Line:
			{
				if (preset.fHalfWidth <= 0.f)
					return "line half width must be positive";
			} break;
			case HAZARD_KIND::Sector:
			{
				if (preset.fRadius <= 0.f)
					return "sector radius must be positive";
				if (preset.fHalfAngleDeg <= 0.f || preset.fHalfAngleDeg > 180.f)
					return "sector half angle must be in (0, 180]";
			} break;
		}

		return std::nullopt;
	}
}

std::optional<CHazardTable> CHazardTable::Create(const std::vector<HAZARD_PRESET>& vecPresets, uint32_t iTickMs, std::string* pOutError)
{
	if (iTickMs == 0)
	{
		if (pOutError)
			*pOutError = "CHazardTable::Create Failed, iTickMs was 0";

		return std::nullopt;
	}

	CHazardTable table{};

	for (size_t i = 0; i < vecPresets.size(); ++i)
	{
		const HAZARD_PRESET& preset = vecPresets[i];
		if (preset.strId.empty())
		{
			if (pOutError)
				*pOutError = "CHazardTable::Create Failed, id was empty. index: "
				+ std::to_string(i);

			return std::nullopt;
		}

		if (table.Find(preset.strId))
		{
			if (pOutError)
				*pOutError = "CHazardTable::Create Failed, duplicate id: " + preset.strId;

			return std::nullopt;
		}

		std::optional<std::string> errorLog = Find_PresetShapeError(preset);
		if (errorLog.has_value())
		{
			if (pOutError)
				*pOutError = "CHazardTable::Create Failed, " + *errorLog + ". id: " + preset.strId;

			return std::nullopt;
		}

		if (preset.iRehitMs > 0 && preset.iActiveMs == 0)
		{
			if (pOutError)
				*pOutError = "CHazardTable::Create Failed, rehit without active time. id: " + preset.strId;

			return std::nullopt;
		}

		COMPILED_HAZARD result{};
		result.tData = preset;
		result.iWarnTicks = Ms_To_Ticks(preset.iWarnMs, iTickMs);
		result.iActiveTicks = std::max<uint32_t>(1, Ms_To_Ticks(preset.iActiveMs, iTickMs));
		result.iRehitTicks = Ms_To_Ticks(preset.iRehitMs, iTickMs);
		table.m_umapPresets.emplace(preset.strId, result);
	}

	return table;
}

NS_END