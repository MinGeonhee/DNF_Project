#include "pch.h"
#include "HazardFile.h"
#include "JsonCommon.h"

NS_BEGIN(Shared)

using namespace JsonCommon;

namespace
{
	constexpr int32_t HAZARD_FILE_VERSION = 1;

	HAZARD_PRESET Read_Preset(const JSON& j)
	{
		HAZARD_PRESET t{};
		t.strId			= j.at("id").get<std::string>();
		t.eKind			= Read_Enum(j, "kind", HAZARD_KIND_NAMES, HAZARD_KIND::Circle);
		t.fRadius		= j.value("radius", 0.f);
		t.fInnerRadius	= j.value("innerRadius", 0.f);
		t.vHalfSize		= Get_Vec2(j, "halfSize");
		t.fHalfWidth	= j.value("halfWidth", 0.f);
		t.fHalfAngleDeg	= j.value("halfAngleDeg", 0.f);
		t.iWarnMs		= j.value("warnMs", 0u);
		t.iActiveMs		= j.value("activeMs", 0u);
		t.iRehitMs		= j.value("rehitMs", 0u);
		t.iTrackMs		= j.value("trackMs", 0u);
		t.fDamage		= j.value("damage", 0.f);
		t.fHitHeight	= j.value("hitHeight", HIT_HEIGHT_UNLIMITED);
		t.eFill			= Read_Enum(j, "fill", HAZARD_FILL_NAMES, HAZARD_FILL::InsideOut);
		t.strVisualId		= j.value("visual", std::string());
		t.strSpawnEffectId	= j.value("spawnEffect", std::string());
		t.strImpactEffectId	= j.value("impactEffect", std::string());
		t.strProjectileEffectId	= j.value("projectileEffect", std::string());
		return t;
	}

	ORDERED_JSON Write_Preset(const HAZARD_PRESET& t)
	{
		ORDERED_JSON j;
		j["id"] = t.strId;
		j["kind"] = Enum_To_Name(HAZARD_KIND_NAMES, t.eKind);
		// 모양 크기는 그 종류가 쓰는 것만
		switch (t.eKind)
		{
		case HAZARD_KIND::Circle:	j["radius"] = t.fRadius; break;
		case HAZARD_KIND::Ring:		j["radius"] = t.fRadius; j["innerRadius"] = t.fInnerRadius; break;
		case HAZARD_KIND::Box:		j["halfSize"] = To_Json(t.vHalfSize); break;
		case HAZARD_KIND::Line:		j["halfWidth"] = t.fHalfWidth; break;
		case HAZARD_KIND::Sector:	j["radius"] = t.fRadius; j["halfAngleDeg"] = t.fHalfAngleDeg; break;
		}
		j["warnMs"] = t.iWarnMs;
		if (t.iActiveMs)	j["activeMs"] = t.iActiveMs;
		if (t.iRehitMs)		j["rehitMs"] = t.iRehitMs;
		if (t.iTrackMs)		j["trackMs"] = t.iTrackMs;
		j["damage"] = t.fDamage;
		if (t.fHitHeight < HIT_HEIGHT_UNLIMITED)	j["hitHeight"] = t.fHitHeight;
		j["fill"] = Enum_To_Name(HAZARD_FILL_NAMES, t.eFill);
		j["visual"] = t.strVisualId;
		if (!t.strSpawnEffectId.empty())	j["spawnEffect"] = t.strSpawnEffectId;
		if (!t.strImpactEffectId.empty())	j["impactEffect"] = t.strImpactEffectId;
		if (!t.strProjectileEffectId.empty())	j["projectileEffect"] = t.strProjectileEffectId;
		return j;
	}
}

std::optional<std::vector<HAZARD_PRESET>> Load_HazardFile(const std::filesystem::path& Path, std::string* pOutError)
{
	constexpr const char* WHO = "Load_HazardFile";
	const std::optional<JSON> optRoot = Read_File(Path, WHO, pOutError);
	if (!optRoot)
		return std::nullopt;
	try
	{
		if (optRoot->value("version", 0) != HAZARD_FILE_VERSION)
			throw DATA_ERROR{ "unsupported version" };
		std::vector<HAZARD_PRESET> vecPresets;
		for (const JSON& tItem : optRoot->at("presets"))
			vecPresets.push_back(Read_Preset(tItem));
		return vecPresets;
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

bool Save_HazardFile(const std::filesystem::path& Path, const std::vector<HAZARD_PRESET>& vecPresets, std::string* pOutError)
{
	ORDERED_JSON tRoot;
	tRoot["version"] = HAZARD_FILE_VERSION;
	tRoot["presets"] = ORDERED_JSON::array();
	for (const HAZARD_PRESET& tPreset : vecPresets)
		tRoot["presets"].push_back(Write_Preset(tPreset));
	return Write_File(Path, tRoot, "Save_HazardFile", pOutError);
}

NS_END
