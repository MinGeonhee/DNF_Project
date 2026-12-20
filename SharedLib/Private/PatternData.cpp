#include "pch.h"
#include "PatternData.h"

NS_BEGIN(Shared)

namespace
{
	struct ACTION_ERROR_FINDER
	{
		std::optional<std::string> operator()(const LOG_ACTION&) const {return std::nullopt; }
		std::optional<std::string> operator()(const TELEPORT_ACTION&) const { return std::nullopt; }
		std::optional<std::string> operator()(const CHASE_ACTION& tChase) const {
			if (tChase.fSpeed <= 0.f)
				return "chase speed must be positive";
			if (tChase.fStopDist < 0.f)
				return "chase stop dist is negative";
			return std::nullopt;
		}
		std::optional<std::string> operator()(const MOVE_TO_ACTION& tMove) const {
			if (tMove.fSpeed <= 0.f)
				return "move speed must be positive";
			return std::nullopt;
		}
		std::optional<std::string> operator()(const STOP_MOVE_ACTION&) const { return std::nullopt; }
		std::optional<std::string> operator()(const SIGNAL_ACTION& tSignal) const {
			if (tSignal.strSignal.empty())
				return "signal name was empty";
			return std::nullopt;
		}
		std::optional<std::string> operator()(const FILL_HAZARD_ACTION& tFill) const {
			if (tFill.strPresetId.empty())
				return "fill hazard preset id was empty";
			if (tFill.fSpacing <= 0.f)
				return "fill hazard spacing must be positive";
			return std::nullopt;
		}
		std::optional<std::string> operator()(const WAIT_RANDOM_ACTION& tWait) const {
			if (tWait.iMinMs > tWait.iMaxMs)
				return "wait random min is greater than max";
			return std::nullopt;
		}
		std::optional<std::string> operator()(const SPAWN_HAZARD_ACTION& tSpawn) const {
			if (tSpawn.strPresetId.empty())
				return "spawn hazard preset id was empty";
			return std::nullopt;
		}
	};

	std::optional<std::string> Find_ActionError(const ACTION_DATA& tAction)
	{
		return std::visit(ACTION_ERROR_FINDER{}, tAction);
	}
}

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

	for (size_t i=0; i<tData.vecActions.size(); ++i)
	{
		const auto& action = tData.vecActions[i];
		std::optional<std::string> result = Find_ActionError(action.data);
		if (result != std::nullopt)
		{
			if (pOutError)
				*pOutError = "Compile_Pattern Failed, " + *result
				+ ". ID: " + tData.strID +
				" // Index: " + std::to_string(i);
			return std::nullopt;
		}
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