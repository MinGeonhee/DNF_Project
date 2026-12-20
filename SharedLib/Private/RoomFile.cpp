#include "pch.h"
#include "RoomFile.h"
#include <algorithm>
#include "JsonCommon.h"

NS_BEGIN(Shared)

using namespace JsonCommon;

namespace
{
	constexpr int32_t ROOM_FILE_VERSION = 1;
}

std::optional<ROOM_FILE> Load_RoomFile(const std::filesystem::path& Path, std::string* pOutError)
{
	constexpr const char* WHO = "Load_RoomFile";
	const std::optional<JSON> optRoot = Read_File(Path, WHO, pOutError);
	if (!optRoot)
		return std::nullopt;
	try
	{
		const JSON& r = *optRoot;
		if (r.value("version", 0) != ROOM_FILE_VERSION)
			throw DATA_ERROR{ "unsupported version" };
		ROOM_FILE t;
		t.strMapFile			= r.at("map").get<std::string>();
		t.strBossFile			= r.at("boss").get<std::string>();
		t.strBossSpawn			= r.at("spawns").at("boss").get<std::string>();
		t.strPlayerSpawnPrefix	= r.at("spawns").at("playerPrefix").get<std::string>();
		if (r.contains("player"))
		{
			const JSON& p = r.at("player");
			PLAYER_COMBAT_DATA& c = t.tPlayer;
			c.fRadius		= p.value("radius", c.fRadius);
			c.fMaxHp		= p.value("maxHp", c.fMaxHp);
			c.fReviveSec	= p.value("reviveSec", c.fReviveSec);
			if (p.contains("hit"))
			{
				const JSON& h = p.at("hit");
				c.fHitFront		= h.value("front", c.fHitFront);
				c.fHitBack		= h.value("back", c.fHitBack);
				c.fHitDepth		= h.value("depth", c.fHitDepth);
				c.fHitMaxHeight	= h.value("maxHeight", c.fHitMaxHeight);
				c.iHitDamage	= h.value("damage", c.iHitDamage);
			}
		}
		return t;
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

bool Save_RoomFile(const std::filesystem::path& Path, const ROOM_FILE& t, std::string* pOutError)
{
	ORDERED_JSON r;
	r["version"]	= ROOM_FILE_VERSION;
	r["map"]		= t.strMapFile;
	r["boss"]		= t.strBossFile;
	r["spawns"]		= ORDERED_JSON{ { "boss", t.strBossSpawn }, { "playerPrefix", t.strPlayerSpawnPrefix } };
	const PLAYER_COMBAT_DATA& c = t.tPlayer;
	ORDERED_JSON p;
	p["radius"]		= c.fRadius;
	p["maxHp"]		= c.fMaxHp;
	p["reviveSec"]	= c.fReviveSec;
	p["hit"]		= ORDERED_JSON{ { "front", c.fHitFront }, { "back", c.fHitBack }, { "depth", c.fHitDepth },
						{ "maxHeight", c.fHitMaxHeight }, { "damage", c.iHitDamage } };
	r["player"] = p;
	return Write_File(Path, r, "Save_RoomFile", pOutError);
}

std::optional<BOSS_DATA> Build_BossData(const BOSS_FILE& tFile, const std::vector<PATTERN_DOC>& vecDocs, const PATTERN_BUILD_CONTEXT& tContext, std::string* pOutError)
{
	BOSS_DATA t{};
	t.strId				= tFile.strId;
	t.fMaxHp			= tFile.fMaxHp;
	t.fWalkSpeed		= tFile.fWalkSpeed;
	t.fApproachDist		= tFile.fApproachDist;
	t.iRepositionMinMs	= tFile.iRepositionMinMs;
	t.iRepositionMaxMs	= tFile.iRepositionMaxMs;
	t.iRecoverMs		= tFile.iRecoverMs;
	t.vFootSize			= tFile.vFootSize;
	t.vecEntries		= tFile.vecEntries;
	t.optPainGimmick	= tFile.optPainGimmick;
	t.vecAmbientSpawns	= tFile.vecAmbientSpawns;
	t.optTetherTrial	= tFile.optTetherTrial;
	for (const PATTERN_DOC& tDoc : vecDocs)
	{
		std::optional<PATTERN_DATA> optPattern = Build_Pattern(tDoc, tContext, pOutError);
		if (!optPattern)
			return std::nullopt;
		t.vecPatterns.push_back(std::move(*optPattern));
	}
	return t;
}

bool Validate_RoomBundle(const ROOM_BUNDLE& b, std::string* pOutError)
{
	auto Fail = [pOutError](const std::string& strMessage)
	{
		Set_Error(pOutError, "Validate_RoomBundle Failed, " + strMessage);
		return false;
	};
	auto Has_Pattern = [&](const std::string& strId)
	{
		return std::any_of(b.vecPatternDocs.begin(), b.vecPatternDocs.end(), [&](const PATTERN_DOC& d) { return d.strId == strId; });
	};
	auto Has_Hazard = [&](const std::string& strId)
	{
		return std::any_of(b.vecHazards.begin(), b.vecHazards.end(), [&](const HAZARD_PRESET& h) { return h.strId == strId; });
	};
	auto Has_Effect = [&](const std::string& strId) { return strId.empty() || !b.optEffects || b.optEffects->Find(strId); };
	auto Has_Clip = [&](const std::string& strClip) { return strClip.empty() || !b.optClips || b.optClips->Find(strClip); };

	for (const PATTERN_ENTRY& e : b.tBossFile.vecEntries)
		if (!Has_Pattern(e.strPatternID))
			return Fail("entry pattern not found. pattern: " + e.strPatternID);
	for (const HAZARD_PRESET& h : b.vecHazards)
	{
		if (!Has_Effect(h.strSpawnEffectId))	return Fail("hazard spawn effect not found. preset: " + h.strId + " // effect: " + h.strSpawnEffectId);
		if (!Has_Effect(h.strImpactEffectId))	return Fail("hazard impact effect not found. preset: " + h.strId + " // effect: " + h.strImpactEffectId);
		if (!Has_Effect(h.strProjectileEffectId))	return Fail("hazard projectile effect not found. preset: " + h.strId + " // effect: " + h.strProjectileEffectId);
	}
	for (const PICKUP_PRESET& p : b.tBossFile.vecPickups)
	{
		if (!Has_Effect(p.strVisualId))		return Fail("pickup visual effect not found. pickup: " + p.strId + " // effect: " + p.strVisualId);
		if (!Has_Effect(p.strEndEffectId))	return Fail("pickup end effect not found. pickup: " + p.strId + " // effect: " + p.strEndEffectId);
	}
	for (const AMBIENT_SPAWN_DATA& a : b.tBossFile.vecAmbientSpawns)
		if (!Has_Hazard(a.tSpawn.strPresetId))
			return Fail("ambient spawn hazard not found. preset: " + a.tSpawn.strPresetId);
	auto Has_Pickup = [&](const std::string& strId)
	{
		return std::any_of(b.tBossFile.vecPickups.begin(), b.tBossFile.vecPickups.end(), [&](const PICKUP_PRESET& p) { return p.strId == strId; });
	};
	if (b.tBossFile.optPainGimmick)
	{
		const std::string& strOrb = b.tBossFile.optPainGimmick->strOrbPresetId;
		if (!Has_Pickup(strOrb))
			return Fail("pain gimmick orb pickup not found. pickup: " + strOrb);
	}
	if (b.tBossFile.optTetherTrial)
	{
		const TETHER_TRIAL_DATA& d = *b.tBossFile.optTetherTrial;
		if (!Has_Pickup(d.strPillarPickup))	return Fail("tether trial pillar pickup not found. pickup: " + d.strPillarPickup);
		if (!Has_Pickup(d.strShieldPickup))	return Fail("tether trial shield pickup not found. pickup: " + d.strShieldPickup);
		for (const std::string* pEffect : { &d.strLineEffect, &d.strTetherEffect, &d.strShieldEffect })
			if (!Has_Effect(*pEffect))
				return Fail("tether trial effect not found. effect: " + *pEffect);
	}
	if (!Has_Effect(b.tBossFile.tLook.strGroggyEffect))
		return Fail("look groggy effect not found. effect: " + b.tBossFile.tLook.strGroggyEffect);

	const BOSS_LOOK& l = b.tBossFile.tLook;
	for (const std::string* pClip : { &l.strIdle, &l.strAppearFirst, &l.strAppear, &l.strVanish, &l.strWalk, &l.strGroggy, &l.strHover })
		if (!Has_Clip(*pClip))
			return Fail("look clip not found. clip: " + *pClip);
	for (const BOSS_PATTERN_LOOK& p : l.vecPatterns)
	{
		if (!Has_Pattern(p.strPatternId))
			return Fail("look pattern not found. pattern: " + p.strPatternId);
		for (const std::vector<std::string>* pList : { &p.vecStart, &p.vecTeleport, &p.vecEnd, &p.vecUntargetableClips, &p.vecSyncClips })
			for (const std::string& strClip : *pList)
				if (!Has_Clip(strClip))
					return Fail("look clip not found. pattern: " + p.strPatternId + " // clip: " + strClip);
		if (!Has_Clip(p.strMoveClip) || !Has_Clip(p.strSyncClip))
			return Fail("look clip not found. pattern: " + p.strPatternId);
		if (!p.strSyncHazard.empty() && !Has_Hazard(p.strSyncHazard))
			return Fail("look sync hazard not found. pattern: " + p.strPatternId + " // hazard: " + p.strSyncHazard);
		if (!p.strSyncClip.empty() && b.optClips && !b.optClips->Get_MsToFrame(p.strSyncClip, p.iSyncFrame))
			return Fail("look sync frame not in clip. pattern: " + p.strPatternId + " // clip: " + p.strSyncClip + " // frame: " + std::to_string(p.iSyncFrame));
	}
	return true;
}

std::optional<ROOM_BUNDLE> Load_RoomBundle(const std::filesystem::path& RoomPath, std::string* pOutError, bool isNeedMap)
{
	ROOM_BUNDLE b;
	b.RoomPath = RoomPath;
	std::optional<ROOM_FILE> optRoom = Load_RoomFile(RoomPath, pOutError);
	if (!optRoom)
		return std::nullopt;
	b.tRoom = std::move(*optRoom);
	b.MapPath = Resolve_Path(RoomPath, b.tRoom.strMapFile);

	if (isNeedMap)
	{
		b.optMap = Load_Map(b.MapPath, pOutError);
		if (!b.optMap)
			return std::nullopt;
		const std::optional<VEC2> optBoss = Find_Spawn(*b.optMap, b.tRoom.strBossSpawn);
		if (!optBoss)
		{
			Set_Error(pOutError, "Load_RoomBundle Failed, missing spawn. id: " + b.tRoom.strBossSpawn);
			return std::nullopt;
		}
		b.vBossSpawn = *optBoss;
		for (uint8_t i = 0; i < MAX_PLAYERS; ++i)
		{
			const std::string strId = b.tRoom.strPlayerSpawnPrefix + std::to_string(i);
			const std::optional<VEC2> optStart = Find_Spawn(*b.optMap, strId);
			if (!optStart)
			{
				Set_Error(pOutError, "Load_RoomBundle Failed, missing spawn. id: " + strId);
				return std::nullopt;
			}
			b.arrPlayerStart[i] = *optStart;
		}
	}

	b.BossPath = Resolve_Path(RoomPath, b.tRoom.strBossFile);
	std::optional<BOSS_FILE> optBoss = Load_BossFile(b.BossPath, pOutError);
	if (!optBoss)
		return std::nullopt;
	b.tBossFile = std::move(*optBoss);
	const BOSS_FILE& f = b.tBossFile;

	std::optional<std::vector<HAZARD_PRESET>> optHazards = Load_HazardFile(Resolve_Path(b.BossPath, f.strHazardFile), pOutError);
	if (!optHazards)
		return std::nullopt;
	b.vecHazards = std::move(*optHazards);

	std::optional<std::vector<PATTERN_DOC>> optDocs = Load_PatternFile(Resolve_Path(b.BossPath, f.strPatternFile), pOutError);
	if (!optDocs)
		return std::nullopt;
	b.vecPatternDocs = std::move(*optDocs);

	if (!f.strEffectFile.empty())
	{
		b.optEffects = Load_EffectFile(Resolve_Path(b.BossPath, f.strEffectFile), pOutError);
		if (!b.optEffects)
			return std::nullopt;
	}
	if (!f.strClipFile.empty())
	{
		const std::filesystem::path ActionPath = f.strActionFile.empty() ? std::filesystem::path() : Resolve_Path(b.BossPath, f.strActionFile);
		b.optClips = CClipTiming::Load(Resolve_Path(b.BossPath, f.strClipFile), ActionPath, pOutError);
		if (!b.optClips)
			return std::nullopt;
	}
	if (!f.tLook.strBody.empty())
		b.BodySheetPath = Resolve_Path(b.BossPath, f.tLook.strBody);

	if (!Validate_RoomBundle(b, pOutError))
		return std::nullopt;

	const PATTERN_BUILD_CONTEXT tContext{ &b.vecHazards, b.optClips ? &*b.optClips : nullptr };
	std::optional<BOSS_DATA> optData = Build_BossData(f, b.vecPatternDocs, tContext, pOutError);
	if (!optData)
		return std::nullopt;
	b.tBoss = std::move(*optData);
	return b;
}

NS_END
