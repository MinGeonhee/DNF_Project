#include "pch.h"
#include "ClipTiming.h"
#include <algorithm>
#include <cmath>
#include "JsonCommon.h"

NS_BEGIN(Shared)

using namespace JsonCommon;

namespace
{
	constexpr float DEFAULT_FRAME_MS = 100.f;		// 엔진 CClipFile 과 같은 기본값

	struct ACTION_TIMING
	{
		std::string			strName;
		float				fSpeedRate{ 1.f };
		std::vector<float>	vecFrameMs;
	};
}

size_t CLIP_TIMING::Get_StepAt(float fMs) const
{
	if (vecFrames.empty())
		return 0;
	const float fLength = Get_LengthMs();
	const float fLoopStart = Get_LoopStartMs();
	if (isLoop && fMs >= fLength && fLength > fLoopStart)
		fMs = fLoopStart + std::fmod(fMs - fLoopStart, fLength - fLoopStart);
	const auto iter = std::upper_bound(vecEndMs.begin(), vecEndMs.end(), fMs);
	return (std::min)(static_cast<size_t>(iter - vecEndMs.begin()), vecFrames.size() - 1);
}

std::optional<CClipTiming> CClipTiming::Load(const std::filesystem::path& ClipPath, const std::filesystem::path& ActionPath, std::string* pOutError)
{
	constexpr const char* WHO = "CClipTiming::Load";
	const std::optional<JSON> optClipRoot = Read_File(ClipPath, WHO, pOutError);
	if (!optClipRoot)
		return std::nullopt;

	std::vector<ACTION_TIMING> vecActions;
	std::error_code tError;
	if (std::filesystem::exists(ActionPath, tError))
	{
		const std::optional<JSON> optActionRoot = Read_File(ActionPath, WHO, pOutError);
		if (!optActionRoot)
			return std::nullopt;
		try
		{
			for (const auto& tItem : optActionRoot->at("actions").items())
			{
				ACTION_TIMING tAction;
				tAction.strName = tItem.key();
				tAction.fSpeedRate = tItem.value().value("speedRate", 1.f);
				if (tItem.value().contains("frameMs"))
					tAction.vecFrameMs = tItem.value().at("frameMs").get<std::vector<float>>();
				vecActions.push_back(std::move(tAction));
			}
		}
		catch (const JSON::exception& e)
		{
			Set_Error(pOutError, std::string(WHO) + " Failed, action format. path: " + Path_ToUtf8(ActionPath) + " // " + e.what());
			return std::nullopt;
		}
	}

	CClipTiming tResult;
	try
	{
		const JSON& tRoot = *optClipRoot;
		const float fDefaultMs = tRoot.value("defaultFrameMs", DEFAULT_FRAME_MS);
		std::vector<std::string> vecNames;
		for (const auto& tItem : tRoot.at("clips").items())
			vecNames.push_back(tItem.key());

		for (const auto& tItem : tRoot.at("clips").items())
		{
			const JSON& tClip = tItem.value();
			CLIP_TIMING tTiming;
			if (tClip.contains("frames"))
				tTiming.vecFrames = tClip.at("frames").get<std::vector<uint32_t>>();
			else
			{
				const uint32_t iStart = tClip.at("start").get<uint32_t>();
				const uint32_t iEnd = tClip.at("end").get<uint32_t>();
				for (uint32_t i = iStart; i <= iEnd; ++i)
					tTiming.vecFrames.push_back(i);
			}
			if (tTiming.vecFrames.empty())
				throw DATA_ERROR{ "empty clip. clip: " + tItem.key() };
			tTiming.isLoop = tClip.value("loop", false);
			tTiming.iLoopFrom = tClip.value("loopFrom", 0u);
			const float fClipMs = tClip.value("frameMs", fDefaultMs);
			if (fClipMs <= 0.f)
				throw DATA_ERROR{ "frameMs must be positive. clip: " + tItem.key() };

			// 이 클립의 Action : 이름 앞부분이 이 클립이고, 더 길게 맞는 클립이 없는 첫 Action
			const ACTION_TIMING* pAction = nullptr;
			for (const ACTION_TIMING& tAction : vecActions)
			{
				if (tAction.strName.compare(0, tItem.key().size(), tItem.key()) != 0)
					continue;
				const bool isLongerOwner = std::any_of(vecNames.begin(), vecNames.end(), [&](const std::string& strOther)
					{ return strOther.size() > tItem.key().size() && tAction.strName.compare(0, strOther.size(), strOther) == 0; });
				if (isLongerOwner)
					continue;
				pAction = &tAction;
				break;
			}
			const bool	hasFrameMs	= pAction && pAction->vecFrameMs.size() == tTiming.vecFrames.size();
			const float	fSpeed		= (pAction && pAction->fSpeedRate > 0.f) ? pAction->fSpeedRate : 1.f;
			float fAccMs = 0.f;
			for (size_t i = 0; i < tTiming.vecFrames.size(); ++i)
			{
				fAccMs += (std::max)(hasFrameMs ? pAction->vecFrameMs[i] : fClipMs, 1.f) / fSpeed;
				tTiming.vecEndMs.push_back(fAccMs);
			}
			tResult.m_umapClips.emplace(tItem.key(), std::move(tTiming));
		}
	}
	catch (const JSON::exception& e)
	{
		Set_Error(pOutError, std::string(WHO) + " Failed, clip format. path: " + Path_ToUtf8(ClipPath) + " // " + e.what());
		return std::nullopt;
	}
	catch (const DATA_ERROR& e)
	{
		Set_Error(pOutError, std::string(WHO) + " Failed, " + e.strMessage + ". path: " + Path_ToUtf8(ClipPath));
		return std::nullopt;
	}
	return tResult;
}

const CLIP_TIMING* CClipTiming::Find(const std::string& strClip) const
{
	const auto iter = m_umapClips.find(strClip);
	return iter == m_umapClips.end() ? nullptr : &iter->second;
}

std::optional<float> CClipTiming::Get_LengthMs(const std::string& strClip) const
{
	const CLIP_TIMING* pClip = Find(strClip);
	if (!pClip)
		return std::nullopt;
	return pClip->Get_LengthMs();
}

std::optional<float> CClipTiming::Get_MsToFrame(const std::string& strClip, uint32_t iFrame) const
{
	const CLIP_TIMING* pClip = Find(strClip);
	if (!pClip)
		return std::nullopt;
	for (size_t i = 0; i < pClip->vecFrames.size(); ++i)
		if (pClip->vecFrames[i] == iFrame)
			return i == 0 ? 0.f : pClip->vecEndMs[i - 1];
	return std::nullopt;
}

NS_END
