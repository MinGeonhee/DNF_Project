#include "pch.h"
#include "EffectData.h"
#include "JsonCommon.h"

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
			if (t.strNormalImg.empty() && t.strAddImg.empty())
				throw DATA_ERROR{ "effect has no image. id: " + t.strId };
			if (t.fFps <= 0.f)
				throw DATA_ERROR{ "fps must be positive. id: " + t.strId };
			if (tTable.Find(t.strId))
				throw DATA_ERROR{ "duplicate effect id. id: " + t.strId };
			tTable.vecEffects.push_back(std::move(t));
		}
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
		tRoot["effects"].push_back(std::move(j));
	}
	return Write_File(Path, tRoot, "Save_EffectFile", pOutError);
}

NS_END
