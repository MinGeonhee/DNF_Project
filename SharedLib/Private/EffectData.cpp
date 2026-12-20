#include "pch.h"
#include "EffectData.h"
#include "JsonCommon.h"
#include <functional>

NS_BEGIN(Shared)

using namespace JsonCommon;

namespace
{
	constexpr int32_t EFFECT_FILE_VERSION = 1;

	template<typename ENUM, size_t N>
	ENUM Read_NameIndex(const JSON& j, const char* pKey, const char* const (&arrNames)[N], ENUM eDefault)
	{
		if (!j.contains(pKey))
			return eDefault;
		const std::string strName = j.at(pKey).get<std::string>();
		for (size_t i = 0; i < N; ++i)
			if (strName == arrNames[i])
				return static_cast<ENUM>(i);
		throw DATA_ERROR{ std::string("unknown ") + pKey + ". value: " + strName };
	}
}

bool Validate_EffectRefs(const EFFECT_TABLE& tTable, std::string* pOutError)
{
	// 조각·이어 틀 ID 가 표에 있는지, 자기 자신으로 돌아오는 고리가 없는지 (있으면 클라가 끝없이 틂)
	for (const EFFECT_DESC& t : tTable.vecEffects)
	{
		for (const EFFECT_PART& p : t.vecParts)
			if (nullptr == tTable.Find(p.strEffectId))
			{
				Set_Error(pOutError, "effect part not found. id: " + t.strId + " // part: " + p.strEffectId);
				return false;
			}
		if (!t.strNextId.empty() && nullptr == tTable.Find(t.strNextId))
		{
			Set_Error(pOutError, "effect next not found. id: " + t.strId + " // next: " + t.strNextId);
			return false;
		}
		// 꺼질 때 이펙트는 키 없이 한 번 틀므로 고리 검사는 하지 않는다
		if (!t.strStopId.empty() && nullptr == tTable.Find(t.strStopId))
		{
			Set_Error(pOutError, "effect stopEffect not found. id: " + t.strId + " // stopEffect: " + t.strStopId);
			return false;
		}
	}

	// 깊이 우선 : 0 = 안 봄, 1 = 보는 중, 2 = 끝
	std::vector<int> vecState(tTable.vecEffects.size(), 0);
	auto Index_Of = [&](const std::string& strId) -> size_t
	{
		for (size_t i = 0; i < tTable.vecEffects.size(); ++i)
			if (tTable.vecEffects[i].strId == strId)
				return i;
		return tTable.vecEffects.size();
	};
	std::string strCycleAt;
	std::function<bool(size_t)> fnVisit = [&](size_t i) -> bool
	{
		if (vecState[i] == 2) return true;
		if (vecState[i] == 1) { strCycleAt = tTable.vecEffects[i].strId; return false; }
		vecState[i] = 1;
		const EFFECT_DESC& t = tTable.vecEffects[i];
		for (const EFFECT_PART& p : t.vecParts)
			if (!fnVisit(Index_Of(p.strEffectId))) return false;
		if (!t.strNextId.empty() && !fnVisit(Index_Of(t.strNextId))) return false;
		vecState[i] = 2;
		return true;
	};
	for (size_t i = 0; i < tTable.vecEffects.size(); ++i)
		if (!fnVisit(i))
		{
			Set_Error(pOutError, "effect refers back to itself (parts/next cycle). id: " + strCycleAt);
			return false;
		}
	return true;
}

std::optional<EFFECT_TABLE> Load_EffectFile(const std::filesystem::path& Path, std::string* pOutError)
{
	constexpr const char* WHO = "Load_EffectFile";
	const std::optional<JSON> optRoot = Read_File(Path, WHO, pOutError);
	if (!optRoot)
		return std::nullopt;
	try
	{
		if (optRoot->value("version", 0) != EFFECT_FILE_VERSION)
			throw DATA_ERROR{ "unsupported version" };
		EFFECT_TABLE tTable;
		tTable.strImageDir = optRoot->at("imageDir").get<std::string>();
		tTable.ImageDir = Resolve_Path(Path, tTable.strImageDir);
		for (const JSON& j : optRoot->at("effects"))
		{
			EFFECT_DESC t;
			t.strId			= j.at("id").get<std::string>();
			t.strNormalImg	= j.value("normal", std::string());
			t.strAddImg		= j.value("add", std::string());
			t.eLayer		= Read_NameIndex(j, "layer", EFFECT_LAYER_NAMES, EFFECT_LAYER::Object);
			t.ePivot		= Read_NameIndex(j, "pivot", EFFECT_PIVOT_NAMES, EFFECT_PIVOT::Sheet);
			t.fFps			= j.value("fps", 20.f);
			t.fScale		= j.value("scale", 1.f);
			t.isLoop		= j.value("loop", false);
			t.isFlipWithBoss = j.value("flipWithBoss", false);
			t.fForwardDeg	= j.value("forwardDeg", 0.f);
			t.strNextId		= j.value("next", std::string());
			t.isHold		= j.value("hold", false);
			t.eStop			= Read_NameIndex(j, "stop", EFFECT_STOP_NAMES, EFFECT_STOP::Cut);
			t.strStopId		= j.value("stopEffect", std::string());
			if (j.contains("parts"))
			{
				for (const JSON& p : j.at("parts"))
				{
					EFFECT_PART tPart;
					tPart.strEffectId	= p.at("effect").get<std::string>();
					tPart.vOffset		= Get_Vec2(p, "offset");
					tPart.iDelayMs		= p.value("delayMs", 0u);
					tPart.fScale		= p.value("scale", 1.f);
					t.vecParts.push_back(std::move(tPart));
				}
			}
			if (t.strNormalImg.empty() && t.strAddImg.empty() && t.vecParts.empty())
				throw DATA_ERROR{ "effect has no image and no parts. id: " + t.strId };
			if (t.fFps <= 0.f)
				throw DATA_ERROR{ "fps must be positive. id: " + t.strId };
			if (tTable.Find(t.strId))
				throw DATA_ERROR{ "duplicate effect id. id: " + t.strId };
			tTable.vecEffects.push_back(std::move(t));
		}
		std::string strRefError;
		if (!Validate_EffectRefs(tTable, &strRefError))
			throw DATA_ERROR{ strRefError };
		return tTable;
	}
	catch (const JSON::exception& e)
	{
		Set_Error(pOutError, std::string(WHO) + " Failed, format. path: " + Path_ToUtf8(Path) + " // " + e.what());
	}
	catch (const DATA_ERROR& e)
	{
		Set_Error(pOutError, std::string(WHO) + " Failed, " + e.strMessage + ". path: " + Path_ToUtf8(Path));
	}
	return std::nullopt;
}

bool Save_EffectFile(const std::filesystem::path& Path, const EFFECT_TABLE& tTable, std::string* pOutError)
{
	ORDERED_JSON tRoot;
	tRoot["version"] = EFFECT_FILE_VERSION;
	tRoot["imageDir"] = tTable.strImageDir;
	tRoot["effects"] = ORDERED_JSON::array();
	for (const EFFECT_DESC& t : tTable.vecEffects)
	{
		ORDERED_JSON j;
		j["id"] = t.strId;
		if (!t.strNormalImg.empty())	j["normal"] = t.strNormalImg;
		if (!t.strAddImg.empty())		j["add"] = t.strAddImg;
		j["layer"] = EFFECT_LAYER_NAMES[static_cast<size_t>(t.eLayer)];
		j["pivot"] = EFFECT_PIVOT_NAMES[static_cast<size_t>(t.ePivot)];
		j["fps"] = t.fFps;
		j["scale"] = t.fScale;
		j["loop"] = t.isLoop;
		j["flipWithBoss"] = t.isFlipWithBoss;
		if (t.fForwardDeg != 0.f)
			j["forwardDeg"] = t.fForwardDeg;
		if (!t.strNextId.empty())
			j["next"] = t.strNextId;
		if (t.isHold)
			j["hold"] = true;
		if (t.eStop != EFFECT_STOP::Cut)
			j["stop"] = EFFECT_STOP_NAMES[static_cast<size_t>(t.eStop)];
		if (!t.strStopId.empty())
			j["stopEffect"] = t.strStopId;
		if (!t.vecParts.empty())
		{
			j["parts"] = ORDERED_JSON::array();
			for (const EFFECT_PART& tPart : t.vecParts)
			{
				ORDERED_JSON p;
				p["effect"] = tPart.strEffectId;
				if (tPart.vOffset.fX != 0.f || tPart.vOffset.fY != 0.f)	p["offset"] = To_Json(tPart.vOffset);
				if (tPart.iDelayMs != 0)								p["delayMs"] = tPart.iDelayMs;
				if (tPart.fScale != 1.f)								p["scale"] = tPart.fScale;
				j["parts"].push_back(std::move(p));
			}
		}
		tRoot["effects"].push_back(std::move(j));
	}
	return Write_File(Path, tRoot, "Save_EffectFile", pOutError);
}

NS_END
