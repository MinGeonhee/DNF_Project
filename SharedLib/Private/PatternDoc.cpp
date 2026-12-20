#include "pch.h"
#include "PatternDoc.h"
#include <algorithm>
#include <cmath>
#include "ClipTiming.h"
#include "FloorSpace.h"
#include "JsonCommon.h"

NS_BEGIN(Shared)

using namespace JsonCommon;

namespace
{
	constexpr int32_t PATTERN_FILE_VERSION = 1;

	// ===== 읽기 =====
	TIME_SPEC Read_Time(const JSON& j)
	{
		TIME_SPEC t;
		if (j.is_number())
		{
			t.iMs = j.get<int32_t>();
			return t;
		}
		t.iMs = j.value("ms", 0);
		if (j.contains("add"))	t.vecAdd = j.at("add").get<std::vector<std::string>>();
		if (j.contains("sub"))	t.vecSub = j.at("sub").get<std::vector<std::string>>();
		return t;
	}

	TIME_SPEC Read_TimeKey(const JSON& j, const char* pKey)
	{
		return j.contains(pKey) ? Read_Time(j.at(pKey)) : TIME_SPEC{};
	}

	MOVE_TARGET Read_Target(const JSON& j, const char* pKey)
	{
		MOVE_TARGET t{};
		if (!j.contains(pKey))
			return t;
		const JSON& o = j.at(pKey);
		t.eAnchor = Read_Enum(o, "anchor", MOVE_ANCHOR_NAMES, MOVE_ANCHOR::World);
		t.vOffset = Get_Vec2(o, "offset");
		return t;
	}

	SPAWN_HAZARD_ACTION Read_Spawn(const JSON& j)
	{
		SPAWN_HAZARD_ACTION t{};
		t.strPresetId	= j.at("preset").get<std::string>();
		t.tPos			= Read_Target(j, "pos");
		t.tTarget		= Read_Target(j, "target");
		t.eTrack		= Read_Enum(j, "track", HAZARD_TRACK_NAMES, HAZARD_TRACK::None);
		t.tSource		= Read_Target(j, "source");
		t.fSourceHeight	= j.value("sourceHeight", 0.f);
		t.iVisibleMask	= j.value("visibleMask", static_cast<uint32_t>(VISIBLE_ALL)) & 0xFFu;
		return t;
	}

	DOC_ACTION_DATA Read_Data(const JSON& j)
	{
		const std::string strType = j.at("type").get<std::string>();
		if (strType == "log")		return DOC_LOG{ j.value("text", std::string()) };
		if (strType == "teleport")	return DOC_TELEPORT{ Read_Target(j, "target"), j.value("ignoreGrid", false) };
		if (strType == "chase")		return DOC_CHASE{ j.value("speed", 0.f), j.value("stopDist", 0.f), Read_TimeKey(j, "duration") };
		if (strType == "moveTo")	return DOC_MOVE_TO{ Read_Target(j, "target"), j.value("speed", 0.f), Read_TimeKey(j, "duration"), j.value("ignoreGrid", false) };
		if (strType == "stop")		return DOC_STOP{};
		if (strType == "wait")		return DOC_WAIT{ j.value("minMs", 0u), j.value("maxMs", 0u) };
		if (strType == "spawn")		return DOC_SPAWN{ Read_Spawn(j) };
		if (strType == "fill")		return DOC_FILL{ j.at("preset").get<std::string>(), j.value("gap", 0.f), j.value("bandPreset", std::string()) };
		if (strType == "ring")		return DOC_RING{ j.at("preset").get<std::string>(), Read_Target(j, "center"), j.value("count", 8u), j.value("startDeg", 0.f), j.value("gap", 0.f) };
		if (strType == "spiral")	return DOC_SPIRAL{ j.at("preset").get<std::string>(), Read_Target(j, "center"), j.value("startRadius", 0.f), j.value("gap", 0.f), j.value("stepMs", 0u), j.value("startDeg", -90.f),
										   j.value("aspect", 1.f), j.value("endRadius", 0.f) };
		if (strType == "row")
		{
			DOC_ROW t{};
			t.strPresetId		= j.at("preset").get<std::string>();
			t.strAltPresetId	= j.value("altPreset", std::string());
			t.iAltEvery			= j.value("altEvery", 0u);
			t.eAnchor			= Read_Enum(j, "anchor", MOVE_ANCHOR_NAMES, MOVE_ANCHOR::SelfTowardCenter);
			t.fStartX			= j.value("startX", 0.f);
			t.fStepX			= j.value("stepX", 0.f);
			t.iCount			= j.value("count", 0u);
			t.iStepMs			= j.value("stepMs", 0u);
			t.iRandomLanes		= j.value("randomLanes", 0u);
			t.iRepeat			= (std::max)(1u, j.value("repeat", 1u));
			t.iRepeatMs			= j.value("repeatMs", 0u);
			if (t.iRandomLanes > 255)
				throw DATA_ERROR{ "row randomLanes must be <= 255. preset: " + t.strPresetId };
			return t;
		}
		if (strType == "scatter")
		{
			DOC_SCATTER t{};
			t.strPresetId	= j.at("preset").get<std::string>();
			t.fAreaRadius	= j.value("areaRadius", 0.f);
			t.fGap			= j.value("gap", 0.f);
			t.vecGapsMs		= j.value("gapsMs", std::vector<uint32_t>{});
			t.eAnchor		= Read_Enum(j, "anchor", MOVE_ANCHOR_NAMES, MOVE_ANCHOR::SelfRandom);
			t.iCount		= j.value("count", 0u);
			t.iStepMs		= j.value("stepMs", 0u);
			if (t.eAnchor != MOVE_ANCHOR::SelfRandom && t.eAnchor != MOVE_ANCHOR::MapRandom)
				throw DATA_ERROR{ "scatter anchor must be SelfRandom or MapRandom. preset: " + t.strPresetId };
			return t;
		}
		if (strType == "repeat")
		{
			DOC_REPEAT t{};
			t.tSpawn			= Read_Spawn(j.at("spawn"));
			t.iCount			= j.value("count", 1u);
			t.iStepMs			= j.value("stepMs", 0u);
			t.vPosStep			= Get_Vec2(j, "posStep");
			t.vSourceStep		= Get_Vec2(j, "sourceStep");
			t.vecSourceHeights	= j.value("sourceHeights", std::vector<float>{});
			return t;
		}
		if (strType == "signal")
		{
			DOC_SIGNAL t{ j.at("signal").get<std::string>() };
			if (t.strSignal.empty())
				throw DATA_ERROR{ "signal name was empty" };
			return t;
		}
		throw DATA_ERROR{ "unknown action type. type: " + strType };
	}

	// ===== 쓰기 =====
	ORDERED_JSON Write_Time(const TIME_SPEC& t)
	{
		if (t.vecAdd.empty() && t.vecSub.empty())
			return t.iMs;
		ORDERED_JSON j;
		j["ms"] = t.iMs;
		if (!t.vecAdd.empty())	j["add"] = t.vecAdd;
		if (!t.vecSub.empty())	j["sub"] = t.vecSub;
		return j;
	}

	bool Is_ZeroTime(const TIME_SPEC& t) { return t.iMs == 0 && t.vecAdd.empty() && t.vecSub.empty(); }

	ORDERED_JSON Write_Target(const MOVE_TARGET& t)
	{
		ORDERED_JSON j;
		j["anchor"] = Enum_To_Name(MOVE_ANCHOR_NAMES, t.eAnchor);
		if (t.vOffset.fX != 0.f || t.vOffset.fY != 0.f)
			j["offset"] = To_Json(t.vOffset);
		return j;
	}

	bool Is_DefaultTarget(const MOVE_TARGET& t) { return t.eAnchor == MOVE_ANCHOR::World && t.vOffset.fX == 0.f && t.vOffset.fY == 0.f; }

	void Write_Spawn(ORDERED_JSON& j, const SPAWN_HAZARD_ACTION& t)
	{
		j["preset"] = t.strPresetId;
		if (!Is_DefaultTarget(t.tPos))		j["pos"] = Write_Target(t.tPos);
		if (!Is_DefaultTarget(t.tTarget))	j["target"] = Write_Target(t.tTarget);
		if (t.eTrack != HAZARD_TRACK::None)	j["track"] = Enum_To_Name(HAZARD_TRACK_NAMES, t.eTrack);
		if (!Is_DefaultTarget(t.tSource))	j["source"] = Write_Target(t.tSource);
		if (t.fSourceHeight != 0.f)			j["sourceHeight"] = t.fSourceHeight;
		if (t.iVisibleMask != VISIBLE_ALL)	j["visibleMask"] = t.iVisibleMask;
	}

	struct DOC_WRITER
	{
		ORDERED_JSON& j;
		void operator()(const DOC_LOG& t) const		{ j["text"] = t.strText; }
		void operator()(const DOC_TELEPORT& t) const	{ j["target"] = Write_Target(t.tTarget); if (t.isIgnoreGrid) j["ignoreGrid"] = true; }
		void operator()(const DOC_CHASE& t) const		{ j["speed"] = t.fSpeed; j["stopDist"] = t.fStopDist; if (!Is_ZeroTime(t.tDuration)) j["duration"] = Write_Time(t.tDuration); }
		void operator()(const DOC_MOVE_TO& t) const
		{
			j["target"] = Write_Target(t.tTarget); j["speed"] = t.fSpeed;
			if (!Is_ZeroTime(t.tDuration)) j["duration"] = Write_Time(t.tDuration);
			if (t.isIgnoreGrid) j["ignoreGrid"] = true;
		}
		void operator()(const DOC_STOP&) const		{}
		void operator()(const DOC_WAIT& t) const		{ j["minMs"] = t.iMinMs; j["maxMs"] = t.iMaxMs; }
		void operator()(const DOC_SPAWN& t) const		{ Write_Spawn(j, t.tSpawn); }
		void operator()(const DOC_FILL& t) const		{ j["preset"] = t.strPresetId; j["gap"] = t.fGap; j["bandPreset"] = t.strBandPresetId; }
		void operator()(const DOC_RING& t) const
		{
			j["preset"] = t.strPresetId; j["center"] = Write_Target(t.tCenter); j["count"] = t.iCount;
			if (t.fStartDeg != 0.f) j["startDeg"] = t.fStartDeg;
			j["gap"] = t.fGap;
		}
		void operator()(const DOC_SPIRAL& t) const
		{
			j["preset"] = t.strPresetId; j["center"] = Write_Target(t.tCenter); j["startRadius"] = t.fStartRadius;
			j["gap"] = t.fGap; j["stepMs"] = t.iStepMs; j["startDeg"] = t.fStartDeg;
			if (t.fAspect != 1.f)		j["aspect"] = t.fAspect;
			if (t.fEndRadius > 0.f)		j["endRadius"] = t.fEndRadius;
		}
		void operator()(const DOC_ROW& t) const
		{
			j["preset"] = t.strPresetId;
			if (!t.strAltPresetId.empty()) { j["altPreset"] = t.strAltPresetId; j["altEvery"] = t.iAltEvery; }
			j["anchor"] = Enum_To_Name(MOVE_ANCHOR_NAMES, t.eAnchor);
			j["startX"] = t.fStartX; j["stepX"] = t.fStepX; j["count"] = t.iCount; j["stepMs"] = t.iStepMs;
			if (t.iRandomLanes > 0)	j["randomLanes"] = t.iRandomLanes;
			if (t.iRepeat > 1)		{ j["repeat"] = t.iRepeat; j["repeatMs"] = t.iRepeatMs; }
		}
		void operator()(const DOC_SCATTER& t) const
		{
			j["preset"] = t.strPresetId; j["areaRadius"] = t.fAreaRadius; j["gap"] = t.fGap;
			if (t.eAnchor != MOVE_ANCHOR::SelfRandom)	j["anchor"] = Enum_To_Name(MOVE_ANCHOR_NAMES, t.eAnchor);
			if (!t.vecGapsMs.empty())					j["gapsMs"] = t.vecGapsMs;
			else										{ j["count"] = t.iCount; j["stepMs"] = t.iStepMs; }
		}
		void operator()(const DOC_REPEAT& t) const
		{
			ORDERED_JSON tSpawn;
			Write_Spawn(tSpawn, t.tSpawn);
			j["spawn"] = tSpawn; j["count"] = t.iCount; j["stepMs"] = t.iStepMs;
			if (t.vPosStep.fX != 0.f || t.vPosStep.fY != 0.f)			j["posStep"] = To_Json(t.vPosStep);
			if (t.vSourceStep.fX != 0.f || t.vSourceStep.fY != 0.f)	j["sourceStep"] = To_Json(t.vSourceStep);
			if (!t.vecSourceHeights.empty())							j["sourceHeights"] = t.vecSourceHeights;
		}
		void operator()(const DOC_SIGNAL& t) const		{ j["signal"] = t.strSignal; }
	};

	// ===== 만들기 =====
	const HAZARD_PRESET* Find_Preset(const PATTERN_BUILD_CONTEXT& tContext, const std::string& strId)
	{
		if (!tContext.pPresets)
			return nullptr;
		for (const HAZARD_PRESET& tPreset : *tContext.pPresets)
			if (tPreset.strId == strId)
				return &tPreset;
		return nullptr;
	}

	const HAZARD_PRESET& Need_Preset(const PATTERN_BUILD_CONTEXT& tContext, const std::string& strId)
	{
		const HAZARD_PRESET* pPreset = Find_Preset(tContext, strId);
		if (!pPreset)
			throw DATA_ERROR{ "unknown hazard preset. preset: " + strId };
		return *pPreset;
	}

	float Resolve_Ref(const std::string& strRef, const PATTERN_BUILD_CONTEXT& tContext)
	{
		const size_t iColon = strRef.find(':');
		if (iColon == std::string::npos)
			throw DATA_ERROR{ "bad time ref. ref: " + strRef };
		const std::string strKind = strRef.substr(0, iColon);
		const std::string strName = strRef.substr(iColon + 1);
		if (strKind == "warn")		return static_cast<float>(Need_Preset(tContext, strName).iWarnMs);
		if (strKind == "active")	return static_cast<float>(Need_Preset(tContext, strName).iActiveMs);
		if (strKind == "clip")
		{
			if (!tContext.pClips)
				throw DATA_ERROR{ "clip ref without clip timing. ref: " + strRef };
			const size_t iAt = strName.find('@');
			if (iAt == std::string::npos)
			{
				const std::optional<float> optMs = tContext.pClips->Get_LengthMs(strName);
				if (!optMs)
					throw DATA_ERROR{ "unknown clip. ref: " + strRef };
				return *optMs;
			}
			const std::optional<float> optMs = tContext.pClips->Get_MsToFrame(strName.substr(0, iAt), static_cast<uint32_t>(std::stoul(strName.substr(iAt + 1))));
			if (!optMs)
				throw DATA_ERROR{ "unknown clip or frame. ref: " + strRef };
			return *optMs;
		}
		throw DATA_ERROR{ "unknown time ref kind. ref: " + strRef };
	}

	int32_t Resolve_TimeOrThrow(const TIME_SPEC& tTime, const PATTERN_BUILD_CONTEXT& tContext)
	{
		float fMs = static_cast<float>(tTime.iMs);
		for (const std::string& strRef : tTime.vecAdd)	fMs += Resolve_Ref(strRef, tContext);
		for (const std::string& strRef : tTime.vecSub)	fMs -= Resolve_Ref(strRef, tContext);
		const int32_t iMs = static_cast<int32_t>(std::lround(fMs));
		if (iMs < 0)
			throw DATA_ERROR{ "time is negative. ms: " + std::to_string(iMs) };
		return iMs;
	}

	VEC2 Floor_Circle(float fRadius, float fAngleRad)
	{
		return From_FloorSpace(VEC2{ std::cos(fAngleRad) * fRadius, std::sin(fAngleRad) * fRadius });
	}

	// 펼친 액션을 모음. 끝 시각(장판 경고 + 활성, 이동 기간)도 같이 잰다
	struct BUILDER
	{
		const PATTERN_BUILD_CONTEXT&	tContext;
		PATTERN_DATA&					tOut;
		uint32_t						iEndMs{ 0 };
		uint32_t						iNextLaneGroup{ 1 };	// 무작위 줄 묶음 번호 (0 = 묶지 않음)

		void Push(uint32_t iMs, ACTION_DATA tData, uint32_t iLastsMs = 0)
		{
			tOut.vecActions.push_back({ iMs, std::move(tData) });
			iEndMs = (std::max)(iEndMs, iMs + iLastsMs);
		}
		uint32_t Hazard_Lasts(const std::string& strPreset) const
		{
			const HAZARD_PRESET& tPreset = Need_Preset(tContext, strPreset);
			return tPreset.iWarnMs + tPreset.iActiveMs;
		}
		void Push_Spawn(uint32_t iMs, const SPAWN_HAZARD_ACTION& tSpawn)
		{
			Push(iMs, tSpawn, Hazard_Lasts(tSpawn.strPresetId));
		}
		SPAWN_HAZARD_ACTION Spawn_At(const std::string& strPreset, MOVE_TARGET tPos) const
		{
			SPAWN_HAZARD_ACTION t{};
			t.strPresetId = strPreset;
			t.tPos = tPos;
			return t;
		}
	};

	struct DOC_EXPANDER
	{
		BUILDER&	b;
		uint32_t	iMs;

		void operator()(const DOC_LOG& t) const			{ b.Push(iMs, LOG_ACTION{ t.strText }); }
		void operator()(const DOC_TELEPORT& t) const	{ b.Push(iMs, TELEPORT_ACTION{ t.tTarget, t.isIgnoreGrid }); }
		void operator()(const DOC_CHASE& t) const
		{
			const uint32_t iDuration = static_cast<uint32_t>(Resolve_TimeOrThrow(t.tDuration, b.tContext));
			b.Push(iMs, CHASE_ACTION{ t.fSpeed, t.fStopDist, iDuration }, iDuration);
		}
		void operator()(const DOC_MOVE_TO& t) const
		{
			const uint32_t iDuration = static_cast<uint32_t>(Resolve_TimeOrThrow(t.tDuration, b.tContext));
			b.Push(iMs, MOVE_TO_ACTION{ t.tTarget, t.fSpeed, iDuration, t.isIgnoreGrid }, iDuration);
		}
		void operator()(const DOC_STOP&) const			{ b.Push(iMs, STOP_MOVE_ACTION{}); }
		void operator()(const DOC_WAIT& t) const		{ b.Push(iMs, WAIT_RANDOM_ACTION{ t.iMinMs, t.iMaxMs }); }
		void operator()(const DOC_SPAWN& t) const		{ b.Push_Spawn(iMs, t.tSpawn); }
		void operator()(const DOC_FILL& t) const
		{
			const HAZARD_PRESET& tPreset = Need_Preset(b.tContext, t.strPresetId);
			const HAZARD_PRESET& tBand = Need_Preset(b.tContext, t.strBandPresetId);
			// 띠 반폭 (정규화 깊이 → 월드). Line 은 반폭, Box 는 세로 반길이
			const float fBandHalf = (tBand.eKind == HAZARD_KIND::Box) ? tBand.vHalfSize.fY : tBand.fHalfWidth;
			const float fGapHalfDepth = From_FloorSpace(VEC2{ 0.f, fBandHalf + tPreset.fRadius }).fY;
			b.Push(iMs, FILL_HAZARD_ACTION{ t.strPresetId, tPreset.fRadius * 2.f + t.fGap, fGapHalfDepth }, tPreset.iWarnMs + tPreset.iActiveMs);
		}
		void operator()(const DOC_RING& t) const
		{
			if (t.iCount < 2)
				throw DATA_ERROR{ "ring count must be 2 or more" };
			const HAZARD_PRESET& tPreset = Need_Preset(b.tContext, t.strPresetId);
			const float fStep = PI * 2.f / static_cast<float>(t.iCount);
			const float fRingRadius = (tPreset.fRadius * 2.f + t.fGap) / (2.f * std::sin(fStep * 0.5f));
			for (uint32_t i = 0; i < t.iCount; ++i)
			{
				MOVE_TARGET tPos = t.tCenter;
				tPos.vOffset += Floor_Circle(fRingRadius, Deg_To_Rad(t.fStartDeg) + fStep * static_cast<float>(i));
				b.Push_Spawn(iMs, b.Spawn_At(t.strPresetId, tPos));
			}
		}
		void operator()(const DOC_SPIRAL& t) const
		{
			const HAZARD_PRESET& tPreset = Need_Preset(b.tContext, t.strPresetId);
			const float fSpacing = tPreset.fRadius * 2.f + t.fGap;
			if (fSpacing <= 0.f)
				throw DATA_ERROR{ "spiral spacing must be positive. preset: " + t.strPresetId };
			if (t.fAspect <= 0.f || t.fAspect > 1.f)
				throw DATA_ERROR{ "spiral aspect must be in (0, 1]. preset: " + t.strPresetId };

			// 타원 나선 (정규화 공간) : 가로 반지름 fRadiusX, 세로 fRadiusY (시작 = startRadius, startRadius × aspect).
			// 한 바퀴에 두 반지름이 똑같이 (지름 + gap) × 1.05 만큼 줄어든다 (세로는 0 에서 멈춤 : 맵 깊이가 얕아 가운데 줄만 남음).
			// 각도를 조금씩 늘리며, 앞서 놓은 모든 장판과 지름 + gap 이상 떨어지고 가운데에서 endRadius 이상 떨어진 곳에만 놓는다
			// (겹치면 두 번 맞음). 가로 반지름이 endRadius 아래로 내려가면 끝
			const float fShrinkPerRad	= fSpacing * 1.05f / (PI * 2.f);
			const float fStopRadius		= t.fEndRadius > 0.f ? t.fEndRadius : fSpacing;
			float fRadiusX = t.fStartRadius;
			float fRadiusY = t.fStartRadius * t.fAspect;
			float fAngle = Deg_To_Rad(t.fStartDeg);
			uint32_t iTime = iMs;
			std::vector<VEC2> vecPlaced;

			auto Is_Free = [&](const VEC2& v)
			{
				if (t.fEndRadius > 0.f && v.Dot(v) < t.fEndRadius * t.fEndRadius)
					return false;
				for (const VEC2& vOther : vecPlaced)
				{
					const VEC2 vDiff = v - vOther;
					if (vDiff.Dot(vDiff) < fSpacing * fSpacing)
						return false;
				}
				return true;
			};

			constexpr float		DELTA		= 0.01f;
			constexpr uint32_t	MAX_SPIRAL	= 512;		// 잘못된 값으로 끝없이 돌지 않게
			while (fRadiusX > fStopRadius && vecPlaced.size() < MAX_SPIRAL)
			{
				const VEC2 vPoint{ std::cos(fAngle) * fRadiusX, std::sin(fAngle) * fRadiusY };
				if (Is_Free(vPoint))
				{
					MOVE_TARGET tPos = t.tCenter;
					tPos.vOffset += From_FloorSpace(vPoint);
					b.Push_Spawn(iTime, b.Spawn_At(t.strPresetId, tPos));
					iTime += t.iStepMs;
					vecPlaced.push_back(vPoint);
				}
				fAngle += DELTA;
				fRadiusX -= fShrinkPerRad * DELTA;
				fRadiusY = (std::max)(0.f, fRadiusY - fShrinkPerRad * DELTA);
			}
			if (t.fEndRadius <= 0.f)
				b.Push_Spawn(iTime, b.Spawn_At(t.strPresetId, t.tCenter));		// 마지막 가운데 (endRadius 가 없을 때만)
		}
		void operator()(const DOC_ROW& t) const
		{
			for (uint32_t r = 0; r < t.iRepeat; ++r)
			{
				// 무작위 줄이면 줄(반복)마다 새 묶음 번호 : 실행할 때 묶음마다 줄을 하나 고름
				const uint32_t iGroup = t.iRandomLanes > 0 ? b.iNextLaneGroup++ : 0;
				const uint32_t iStart = iMs + t.iRepeatMs * r;
				for (uint32_t i = 0; i < t.iCount; ++i)
				{
					const bool isAlt = !t.strAltPresetId.empty() && t.iAltEvery > 0 && (i % t.iAltEvery) == 0;
					const MOVE_TARGET tPos{ t.eAnchor, VEC2{ t.fStartX + t.fStepX * static_cast<float>(i), 0.f } };
					SPAWN_HAZARD_ACTION tSpawn = b.Spawn_At(isAlt ? t.strAltPresetId : t.strPresetId, tPos);
					tSpawn.iLaneGroup = iGroup;
					tSpawn.iLaneCount = static_cast<uint8_t>(t.iRandomLanes);
					b.Push_Spawn(iStart + t.iStepMs * i, tSpawn);
				}
			}
		}
		void operator()(const DOC_SCATTER& t) const
		{
			const HAZARD_PRESET& tPreset = Need_Preset(b.tContext, t.strPresetId);
			// 떨어질 거리 = 장판 지름 + gap (사각형은 긴 변)
			const float fSize = tPreset.eKind == HAZARD_KIND::Box ? (std::max)(tPreset.vHalfSize.fX, tPreset.vHalfSize.fY) * 2.f : tPreset.fRadius * 2.f;
			const MOVE_TARGET tPos{ t.eAnchor, VEC2{ t.fAreaRadius, fSize + t.fGap } };
			uint32_t iTime = iMs;
			if (!t.vecGapsMs.empty())
			{
				for (uint32_t iGap : t.vecGapsMs)
				{
					iTime += iGap;
					b.Push_Spawn(iTime, b.Spawn_At(t.strPresetId, tPos));
				}
				return;
			}
			for (uint32_t i = 0; i < t.iCount; ++i)
				b.Push_Spawn(iMs + t.iStepMs * i, b.Spawn_At(t.strPresetId, tPos));
		}
		void operator()(const DOC_REPEAT& t) const
		{
			for (uint32_t i = 0; i < t.iCount; ++i)
			{
				SPAWN_HAZARD_ACTION tSpawn = t.tSpawn;
				tSpawn.tPos.vOffset += t.vPosStep * static_cast<float>(i);
				tSpawn.tSource.vOffset += t.vSourceStep * static_cast<float>(i);
				if (!t.vecSourceHeights.empty())
					tSpawn.fSourceHeight = t.vecSourceHeights[i % t.vecSourceHeights.size()];
				b.Push_Spawn(iMs + t.iStepMs * i, tSpawn);
			}
		}
		void operator()(const DOC_SIGNAL& t) const		{ b.Push(iMs, SIGNAL_ACTION{ t.strSignal }); }
	};
}

std::optional<std::vector<PATTERN_DOC>> Load_PatternFile(const std::filesystem::path& Path, std::string* pOutError)
{
	constexpr const char* WHO = "Load_PatternFile";
	const std::optional<JSON> optRoot = Read_File(Path, WHO, pOutError);
	if (!optRoot)
		return std::nullopt;
	std::string strWhere;
	try
	{
		if (optRoot->value("version", 0) != PATTERN_FILE_VERSION)
			throw DATA_ERROR{ "unsupported version" };
		std::vector<PATTERN_DOC> vecPatterns;
		for (const JSON& tItem : optRoot->at("patterns"))
		{
			PATTERN_DOC tDoc;
			tDoc.strId = tItem.at("id").get<std::string>();
			strWhere = " pattern: " + tDoc.strId;
			tDoc.tTail = Read_TimeKey(tItem, "tail");
			for (const JSON& tAction : tItem.at("actions"))
				tDoc.vecActions.push_back({ Read_TimeKey(tAction, "t"), Read_Data(tAction) });
			vecPatterns.push_back(std::move(tDoc));
		}
		return vecPatterns;
	}
	catch (const JSON::exception& e)
	{
		Set_Error(pOutError, std::string(WHO) + " Failed, format." + strWhere + " path: " + Path_ToUtf8(Path) + " // " + e.what());
	}
	catch (const DATA_ERROR& e)
	{
		Set_Error(pOutError, std::string(WHO) + " Failed, " + e.strMessage + "." + strWhere + " path: " + Path_ToUtf8(Path));
	}
	return std::nullopt;
}

bool Save_PatternFile(const std::filesystem::path& Path, const std::vector<PATTERN_DOC>& vecPatterns, std::string* pOutError)
{
	ORDERED_JSON tRoot;
	tRoot["version"] = PATTERN_FILE_VERSION;
	tRoot["patterns"] = ORDERED_JSON::array();
	for (const PATTERN_DOC& tDoc : vecPatterns)
	{
		ORDERED_JSON tPattern;
		tPattern["id"] = tDoc.strId;
		tPattern["tail"] = Write_Time(tDoc.tTail);
		tPattern["actions"] = ORDERED_JSON::array();
		for (const DOC_ACTION& tAction : tDoc.vecActions)
		{
			ORDERED_JSON j;
			j["t"] = Write_Time(tAction.tTime);
			j["type"] = DOC_ACTION_TYPE_NAMES[tAction.data.index()];
			std::visit(DOC_WRITER{ j }, tAction.data);
			tPattern["actions"].push_back(std::move(j));
		}
		tRoot["patterns"].push_back(std::move(tPattern));
	}
	return Write_File(Path, tRoot, "Save_PatternFile", pOutError);
}

std::optional<int32_t> Resolve_Time(const TIME_SPEC& tTime, const PATTERN_BUILD_CONTEXT& tContext, std::string* pOutError)
{
	try
	{
		return Resolve_TimeOrThrow(tTime, tContext);
	}
	catch (const DATA_ERROR& e)
	{
		Set_Error(pOutError, "Resolve_Time Failed, " + e.strMessage);
	}
	catch (const std::exception& e)		// stoul
	{
		Set_Error(pOutError, std::string("Resolve_Time Failed, bad number. ") + e.what());
	}
	return std::nullopt;
}

std::optional<PATTERN_DATA> Build_Pattern(const PATTERN_DOC& tDoc, const PATTERN_BUILD_CONTEXT& tContext, std::string* pOutError)
{
	PATTERN_DATA tResult{};
	tResult.strID = tDoc.strId;
	BUILDER tBuilder{ tContext, tResult };
	size_t iIndex = 0;
	try
	{
		for (; iIndex < tDoc.vecActions.size(); ++iIndex)
		{
			const DOC_ACTION& tAction = tDoc.vecActions[iIndex];
			const uint32_t iMs = static_cast<uint32_t>(Resolve_TimeOrThrow(tAction.tTime, tContext));
			std::visit(DOC_EXPANDER{ tBuilder, iMs }, tAction.data);
		}
		tResult.iLengthMs = tBuilder.iEndMs + static_cast<uint32_t>(Resolve_TimeOrThrow(tDoc.tTail, tContext));
		if (tResult.iLengthMs == 0 || tResult.vecActions.empty())
			throw DATA_ERROR{ "empty pattern" };
	}
	catch (const DATA_ERROR& e)
	{
		Set_Error(pOutError, "Build_Pattern Failed, " + e.strMessage + ". pattern: " + tDoc.strId + " // index: " + std::to_string(iIndex));
		return std::nullopt;
	}
	catch (const std::exception& e)
	{
		Set_Error(pOutError, "Build_Pattern Failed, " + std::string(e.what()) + ". pattern: " + tDoc.strId + " // index: " + std::to_string(iIndex));
		return std::nullopt;
	}
	return tResult;
}

SPAWN_HAZARD_ACTION JsonCommon::Read_SpawnJson(const JSON& j)
{
	return Read_Spawn(j);
}

void JsonCommon::Write_SpawnJson(ORDERED_JSON& j, const SPAWN_HAZARD_ACTION& t)
{
	Write_Spawn(j, t);
}

NS_END
