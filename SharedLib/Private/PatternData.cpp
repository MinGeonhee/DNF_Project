#include "pch.h"
#include "PatternData.h"

NS_BEGIN(Shared)

std::optional<COMPILED_PATTERN> Compile_Pattern(const PATTERN_DATA& tData, uint32_t iTickMs, std::string* pOutError)
{
	if (tData.strID.empty() || tData.iLengthMs == 0 || tData.vecActions.size() == 0)
	{
		if (pOutError)
			*pOutError = "Compile_Pattern Failed, PATTERN_DATA was invalid";

		return std::nullopt;
	}

	if (iTickMs == 0)
	{
		if (pOutError)
			*pOutError = "Compile_Pattern Failed, iTickMs was 0";

		return std::nullopt;
	}

	COMPILED_PATTERN tResult{};
	tResult.strID = tData.strID;
	tResult.iLengthTicks = Ms_To_Ticks(tData.iLengthMs, iTickMs);
	for (size_t i=0; i< tData.vecActions.size(); ++i)
	{
		const TIMELINE_ACTION& action = tData.vecActions[i];

		TIMED_ACTION tAction{};
		tAction.iTick = Ms_To_Ticks(action.iTimeMs, iTickMs);
		if (tAction.iTick > tResult.iLengthTicks)
		{
			if (pOutError)
				*pOutError = "Compile_Pattern Failed, ID: " + tData.strID + " // Index: " + std::to_string(i) + " // Ms: " + std::to_string(action.iTimeMs);
			return std::nullopt;
		}
		tAction.data = action.data;
		tResult.vecActions.push_back(tAction);
	}

	std::stable_sort(tResult.vecActions.begin(), tResult.vecActions.end(),
		[](const TIMED_ACTION& a, const TIMED_ACTION& b)->bool
		{
			return a.iTick < b.iTick;
		});

	return std::optional<COMPILED_PATTERN>(std::move(tResult));
}

NS_END