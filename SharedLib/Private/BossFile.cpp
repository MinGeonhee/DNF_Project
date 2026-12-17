#include "pch.h"
#include "BossFile.h"
#include "JsonCommon.h"

NS_BEGIN(Shared)

using namespace JsonCommon;

namespace
{
	constexpr int32_t BOSS_FILE_VERSION = 1;

	std::vector<std::string> Read_Strings(const JSON& j, const char* pKey)
	{
		return j.value(pKey, std::vector<std::string>{});
	}

	CONDITION_REF Read_Condition(const JSON& j)
	{
		return CONDITION_REF{ j.at("name").get<std::string>(), j.value("param", 0.f) };
	}

	ORDERED_JSON Write_Condition(const CONDITION_REF& t)
	{
		ORDERED_JSON j;
		j["name"] = t.strName;
		j["param"] = t.fParam;
		return j;
	}
}

std::optional<BOSS_FILE> Load_BossFile(const std::filesystem::path& Path, std::string* pOutError)
{
	constexpr const char* WHO = "Load_BossFile";
	const std::optional<JSON> optRoot = Read_File(Path, WHO, pOutError);
	if (!optRoot)
		return std::nullopt;
	try
	{
		const JSON& r = *optRoot;
		if (r.value("version", 0) != BOSS_FILE_VERSION)
			throw DATA_ERROR{ "unsupported version" };
		BOSS_FILE t;
		t.strId				= r.at("id").get<std::string>();
		t.fMaxHp			= r.at("maxHp").get<float>();
		t.fWalkSpeed		= r.value("walkSpeed", 0.f);
		t.fApproachDist		= r.value("approachDist", 0.f);
		const VEC2 vReposition = Get_Vec2(r, "repositionMs");
		t.iRepositionMinMs	= static_cast<uint32_t>(vReposition.fX);
		t.iRepositionMaxMs	= static_cast<uint32_t>(vReposition.fY);
		t.iRecoverMs		= r.value("recoverMs", 0u);
		t.vFootSize			= Get_Vec2(r, "footSize");

		const JSON& f = r.at("files");
		t.strHazardFile		= f.at("hazard").get<std::string>();
		t.strPatternFile	= f.at("pattern").get<std::string>();
		t.strEffectFile		= f.value("effect", std::string());
		t.strClipFile		= f.value("clip", std::string());
		t.strActionFile		= f.value("action", std::string());

		for (const JSON& j : r.at("entries"))
		{
			PATTERN_ENTRY e{};
			e.strPatternID	= j.at("pattern").get<std::string>();
			e.eCategory		= Read_Enum(j, "category", PATTERN_CATEGORY_NAMES, PATTERN_CATEGORY::Medium);
			e.iWeight		= j.value("weight", 1u);
			e.iPriority		= j.value("priority", 0);
			e.isOnce		= j.value("once", false);
			if (j.contains("requires"))
				for (const JSON& c : j.at("requires"))
					e.vecRequires.push_back(Read_Condition(c));
			if (j.contains("trigger"))
				e.trigger = Read_Condition(j.at("trigger"));
			t.vecEntries.push_back(std::move(e));
		}

		if (r.contains("painGimmick"))
		{
			const JSON& j = r.at("painGimmick");
			PAIN_GIMMICK_DATA p{};
			p.iFirstDelayMs		= j.at("firstDelayMs").get<uint32_t>();
			// 주기 : 숫자 하나 = 고정, [최소, 최대] = 매번 무작위
			if (j.at("intervalMs").is_array())
			{
				p.iIntervalMs		= j.at("intervalMs").at(0).get<uint32_t>();
				p.iIntervalMaxMs	= j.at("intervalMs").at(1).get<uint32_t>();
				if (p.iIntervalMaxMs < p.iIntervalMs)
					throw DATA_ERROR{ "pain gimmick intervalMs max < min" };
			}
			else
				p.iIntervalMs		= j.at("intervalMs").get<uint32_t>();
			p.fDrainPercent		= j.at("drainPercent").get<float>();
			p.strOrbPresetId	= j.at("orbPickup").get<std::string>();
			const VEC2 vScatter = Get_Vec2(j, "scatter");
			p.fScatterMin		= vScatter.fX;
			p.fScatterMax		= vScatter.fY;
			p.iMaxGauge			= j.at("maxGauge").get<uint32_t>();
			p.fSlowRatio		= j.at("slowRatio").get<float>();
			p.iDebuffMs			= j.at("debuffMs").get<uint32_t>();
			p.iMashCount		= j.at("mashCount").get<uint32_t>();
			t.optPainGimmick = p;
		}

		if (r.contains("ambient"))
			for (const JSON& j : r.at("ambient"))
			{
				AMBIENT_SPAWN_DATA a{};
				a.tSpawn			= Read_SpawnJson(j.at("spawn"));
				a.iFirstDelayMs		= j.value("firstDelayMs", 0u);
				// 패턴 연동 : "onPattern": { "categories": [...], "chance": 0.4 }. 없으면 주기 모드 (intervalMs 필수)
				if (j.contains("onPattern"))
				{
					const JSON& o = j.at("onPattern");
					for (const JSON& c : o.at("categories"))
					{
						const std::optional<PATTERN_CATEGORY> optCat = Enum_From_Name(PATTERN_CATEGORY_NAMES, c.get<std::string>());
						if (!optCat)
							throw DATA_ERROR{ "ambient onPattern unknown category. value: " + c.get<std::string>() };
						a.vecOnPatternCategories.push_back(*optCat);
					}
					a.fChance = o.value("chance", 1.f);
					a.iRerollMs = o.value("rerollMs", 0u);
				}
				if (a.vecOnPatternCategories.empty())
				{
					const JSON& tInterval = j.at("intervalMs");
					a.iIntervalMinMs	= tInterval.is_array() ? tInterval.at(0).get<uint32_t>() : tInterval.get<uint32_t>();
					a.iIntervalMaxMs	= tInterval.is_array() ? tInterval.at(1).get<uint32_t>() : a.iIntervalMinMs;
				}
				a.iCount			= j.value("count", 1u);
				const JSON tStep	= j.value("stepMs", JSON(0u));
				a.iStepMs			= tStep.is_array() ? tStep.at(0).get<uint32_t>() : tStep.get<uint32_t>();
				a.iStepMaxMs		= tStep.is_array() ? tStep.at(1).get<uint32_t>() : 0u;
				a.vSourceStep		= Get_Vec2(j, "sourceStep");
				a.vecSourceHeights	= j.value("sourceHeights", std::vector<float>{});
				if ((a.vecOnPatternCategories.empty() && (a.iIntervalMinMs == 0 || a.iIntervalMaxMs < a.iIntervalMinMs)) || a.iCount == 0
					|| a.fChance < 0.f || a.fChance > 1.f)
					throw DATA_ERROR{ "ambient interval/count invalid. preset: " + a.tSpawn.strPresetId };
				t.vecAmbientSpawns.push_back(std::move(a));
			}

		if (r.contains("tetherTrial"))
		{
			const JSON& j = r.at("tetherTrial");
			TETHER_TRIAL_DATA d{};
			d.strSignal			= j.at("signal").get<std::string>();
			d.iCycles			= j.value("cycles", 1u);
			d.iCycleMs			= j.at("cycleMs").get<uint32_t>();
			d.iJudgeMs			= j.at("judgeMs").get<uint32_t>();
			d.strPillarPickup	= j.at("pillarPickup").get<std::string>();
			for (const JSON& p : j.at("pillars"))
				d.vecPillars.push_back(VEC2{ p.at(0).get<float>(), p.at(1).get<float>() });
			d.strShieldPickup	= j.at("shieldPickup").get<std::string>();
			d.vOrigin			= Get_Vec2(j, "origin");
			for (const JSON& l : j.at("lines"))
				d.vecLines.push_back(TETHER_LINE{ l.at("angleDeg").get<float>(), l.at("markDist").get<float>(), l.value("length", 0.f) });
			d.fMarkRadius		= j.at("markRadius").get<float>();
			for (const JSON& p : j.at("anchors"))
				d.vecAnchors.push_back(VEC2{ p.at(0).get<float>(), p.at(1).get<float>() });
			d.iGroggyMs			= j.value("groggyMs", 0u);
			if (j.contains("visual"))
			{
				const JSON& v = j.at("visual");
				d.strLineEffect		= v.value("line", std::string());
				d.strTetherEffect	= v.value("tether", std::string());
				d.strShieldEffect	= v.value("shield", std::string());
			}
			if (d.iCycles == 0 || d.iCycleMs == 0 || d.iJudgeMs >= d.iCycleMs || d.vecPillars.empty()
				|| d.vecLines.empty() || d.vecLines.size() > TETHER_MAX_LINES || d.vecAnchors.empty() || d.fMarkRadius <= 0.f)
				throw DATA_ERROR{ "tetherTrial invalid (cycles/cycleMs/judgeMs/pillars/lines/anchors/markRadius)" };
			t.optTetherTrial = std::move(d);
		}

		if (r.contains("pickups"))
			for (const JSON& j : r.at("pickups"))
			{
				PICKUP_PRESET p{};
				p.strId			= j.at("id").get<std::string>();
				p.fRadius		= j.at("radius").get<float>();
				p.iLifeMs		= j.value("lifeMs", 0u);
				p.eEffect		= Read_Enum(j, "effect", PICKUP_EFFECT_NAMES, PICKUP_EFFECT::None);
				p.fEffectValue	= j.value("value", 0.f);
				p.fFloatHeight	= j.value("floatHeight", 0.f);
				p.strVisualId	= j.value("visual", std::string());
				p.strEndEffectId = j.value("endEffect", std::string());
				if (j.contains("flight"))
				{
					const JSON& f = j.at("flight");
					p.iSpawnFlightMs	= f.value("ms", p.iSpawnFlightMs);
					p.fSpawnFromHeight	= f.value("fromHeight", p.fSpawnFromHeight);
					p.fSpawnArc			= f.value("arc", p.fSpawnArc);
				}
				if (j.contains("absorb"))
				{
					const JSON& f = j.at("absorb");
					p.iAbsorbFlightMs	= f.value("ms", p.iAbsorbFlightMs);
					p.fAbsorbToHeight	= f.value("toHeight", p.fAbsorbToHeight);
					p.fAbsorbArc		= f.value("arc", p.fAbsorbArc);
				}
				t.vecPickups.push_back(std::move(p));
			}

		const JSON& l = r.at("look");
		t.tLook.strBody			= l.value("body", std::string());
		t.tLook.strIdle			= l.value("idle", std::string());
		t.tLook.strAppearFirst	= l.value("appearFirst", std::string());
		t.tLook.strAppear		= l.value("appear", std::string());
		t.tLook.strVanish		= l.value("vanish", std::string());
		t.tLook.strWalk			= l.value("walk", std::string());
		t.tLook.strGroggy		= l.value("groggy", std::string());
		t.tLook.strGroggyEffect	= l.value("groggyEffect", std::string());
		if (l.contains("hover"))
		{
			const JSON& h = l.at("hover");
			t.tLook.strHover		= h.at("clip").get<std::string>();
			t.tLook.fHoverHeight	= h.value("height", 0.f);
			t.tLook.fHoverAmplitude	= h.value("amplitude", 0.f);
			t.tLook.fHoverHz		= h.value("hz", 1.f);
		}
		if (l.contains("patterns"))
			for (const JSON& j : l.at("patterns"))
			{
				BOSS_PATTERN_LOOK p;
				p.strPatternId			= j.at("pattern").get<std::string>();
				p.vecStart				= Read_Strings(j, "start");
				p.vecTeleport			= Read_Strings(j, "teleport");
				p.vecEnd				= Read_Strings(j, "end");
				p.strMoveClip			= j.value("move", std::string());
				p.isFaceCenter			= j.value("faceCenter", false);
				p.vecUntargetableClips	= Read_Strings(j, "untargetable");
				if (j.contains("sync"))
				{
					const JSON& s = j.at("sync");
					p.strSyncHazard	= s.at("hazard").get<std::string>();
					p.vecSyncClips	= Read_Strings(s, "clips");
					p.strSyncClip	= s.at("clip").get<std::string>();
					p.iSyncFrame	= s.at("frame").get<uint32_t>();
				}
				t.tLook.vecPatterns.push_back(std::move(p));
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

bool Save_BossFile(const std::filesystem::path& Path, const BOSS_FILE& t, std::string* pOutError)
{
	ORDERED_JSON r;
	r["version"]		= BOSS_FILE_VERSION;
	r["id"]				= t.strId;
	r["maxHp"]			= t.fMaxHp;
	r["walkSpeed"]		= t.fWalkSpeed;
	r["approachDist"]	= t.fApproachDist;
	r["repositionMs"]	= ORDERED_JSON::array({ t.iRepositionMinMs, t.iRepositionMaxMs });
	r["recoverMs"]		= t.iRecoverMs;
	r["footSize"]		= To_Json(t.vFootSize);

	ORDERED_JSON f;
	f["hazard"]		= t.strHazardFile;
	f["pattern"]	= t.strPatternFile;
	if (!t.strEffectFile.empty())	f["effect"] = t.strEffectFile;
	if (!t.strClipFile.empty())		f["clip"] = t.strClipFile;
	if (!t.strActionFile.empty())	f["action"] = t.strActionFile;
	r["files"] = f;

	r["entries"] = ORDERED_JSON::array();
	for (const PATTERN_ENTRY& e : t.vecEntries)
	{
		ORDERED_JSON j;
		j["pattern"]	= e.strPatternID;
		j["category"]	= Enum_To_Name(PATTERN_CATEGORY_NAMES, e.eCategory);
		j["weight"]		= e.iWeight;
		if (e.iPriority != 0)	j["priority"] = e.iPriority;
		if (e.isOnce)			j["once"] = true;
		if (!e.vecRequires.empty())
		{
			j["requires"] = ORDERED_JSON::array();
			for (const CONDITION_REF& c : e.vecRequires)
				j["requires"].push_back(Write_Condition(c));
		}
		if (e.trigger)	j["trigger"] = Write_Condition(*e.trigger);
		r["entries"].push_back(std::move(j));
	}

	if (t.optPainGimmick)
	{
		const PAIN_GIMMICK_DATA& p = *t.optPainGimmick;
		ORDERED_JSON j;
		j["firstDelayMs"]	= p.iFirstDelayMs;
		if (p.iIntervalMaxMs > p.iIntervalMs)	j["intervalMs"] = ORDERED_JSON::array({ p.iIntervalMs, p.iIntervalMaxMs });
		else								j["intervalMs"] = p.iIntervalMs;
		j["drainPercent"]	= p.fDrainPercent;
		j["orbPickup"]		= p.strOrbPresetId;
		j["scatter"]		= To_Json(VEC2{ p.fScatterMin, p.fScatterMax });
		j["maxGauge"]		= p.iMaxGauge;
		j["slowRatio"]		= p.fSlowRatio;
		j["debuffMs"]		= p.iDebuffMs;
		j["mashCount"]		= p.iMashCount;
		r["painGimmick"] = j;
	}

	if (!t.vecAmbientSpawns.empty())
	{
		r["ambient"] = ORDERED_JSON::array();
		for (const AMBIENT_SPAWN_DATA& a : t.vecAmbientSpawns)
		{
			ORDERED_JSON j;
			ORDERED_JSON tSpawn;
			Write_SpawnJson(tSpawn, a.tSpawn);
			j["spawn"] = tSpawn;
			j["firstDelayMs"] = a.iFirstDelayMs;
			if (!a.vecOnPatternCategories.empty())
			{
				ORDERED_JSON o;
				o["categories"] = ORDERED_JSON::array();
				for (PATTERN_CATEGORY e : a.vecOnPatternCategories)
					o["categories"].push_back(Enum_To_Name(PATTERN_CATEGORY_NAMES, e));
				o["chance"] = a.fChance;
				if (a.iRerollMs > 0)	o["rerollMs"] = a.iRerollMs;
				j["onPattern"] = o;
			}
			else if (a.iIntervalMaxMs > a.iIntervalMinMs)	j["intervalMs"] = ORDERED_JSON::array({ a.iIntervalMinMs, a.iIntervalMaxMs });
			else											j["intervalMs"] = a.iIntervalMinMs;
			j["count"] = a.iCount;
			if (a.iStepMaxMs > a.iStepMs)	j["stepMs"] = ORDERED_JSON::array({ a.iStepMs, a.iStepMaxMs });
			else							j["stepMs"] = a.iStepMs;
			if (a.vSourceStep.fX != 0.f || a.vSourceStep.fY != 0.f)	j["sourceStep"] = To_Json(a.vSourceStep);
			if (!a.vecSourceHeights.empty())						j["sourceHeights"] = a.vecSourceHeights;
			r["ambient"].push_back(std::move(j));
		}
	}

	if (t.optTetherTrial)
	{
		const TETHER_TRIAL_DATA& d = *t.optTetherTrial;
		ORDERED_JSON j;
		j["signal"]			= d.strSignal;
		j["cycles"]			= d.iCycles;
		j["cycleMs"]		= d.iCycleMs;
		j["judgeMs"]		= d.iJudgeMs;
		j["pillarPickup"]	= d.strPillarPickup;
		j["pillars"]		= ORDERED_JSON::array();
		for (const VEC2& v : d.vecPillars)
			j["pillars"].push_back(To_Json(v));
		j["shieldPickup"]	= d.strShieldPickup;
		j["origin"]			= To_Json(d.vOrigin);
		j["lines"]			= ORDERED_JSON::array();
		for (const TETHER_LINE& l : d.vecLines)
		{
			ORDERED_JSON jLine{ { "angleDeg", l.fAngleDeg }, { "markDist", l.fMarkDist } };
			if (l.fLength > 0.f)	jLine["length"] = l.fLength;
			j["lines"].push_back(std::move(jLine));
		}
		j["markRadius"]		= d.fMarkRadius;
		j["anchors"]		= ORDERED_JSON::array();
		for (const VEC2& v : d.vecAnchors)
			j["anchors"].push_back(To_Json(v));
		j["groggyMs"]		= d.iGroggyMs;
		j["visual"]			= ORDERED_JSON{ { "line", d.strLineEffect }, { "tether", d.strTetherEffect }, { "shield", d.strShieldEffect } };
		r["tetherTrial"] = j;
	}

	r["pickups"] = ORDERED_JSON::array();
	for (const PICKUP_PRESET& p : t.vecPickups)
	{
		ORDERED_JSON j;
		j["id"]				= p.strId;
		j["radius"]			= p.fRadius;
		j["lifeMs"]			= p.iLifeMs;
		j["effect"]			= Enum_To_Name(PICKUP_EFFECT_NAMES, p.eEffect);
		j["value"]			= p.fEffectValue;
		j["floatHeight"]	= p.fFloatHeight;
		j["visual"]			= p.strVisualId;
		j["endEffect"]		= p.strEndEffectId;
		j["flight"]			= ORDERED_JSON{ { "ms", p.iSpawnFlightMs }, { "fromHeight", p.fSpawnFromHeight }, { "arc", p.fSpawnArc } };
		if (p.iAbsorbFlightMs > 0)
			j["absorb"]		= ORDERED_JSON{ { "ms", p.iAbsorbFlightMs }, { "toHeight", p.fAbsorbToHeight }, { "arc", p.fAbsorbArc } };
		r["pickups"].push_back(std::move(j));
	}

	const BOSS_LOOK& l = t.tLook;
	ORDERED_JSON jl;
	jl["body"]			= l.strBody;
	jl["idle"]			= l.strIdle;
	jl["appearFirst"]	= l.strAppearFirst;
	jl["appear"]		= l.strAppear;
	jl["vanish"]		= l.strVanish;
	jl["walk"]			= l.strWalk;
	jl["groggy"]		= l.strGroggy;
	if (!l.strGroggyEffect.empty())
		jl["groggyEffect"]	= l.strGroggyEffect;
	if (!l.strHover.empty())
	{
		ORDERED_JSON h;
		h["clip"]		= l.strHover;
		h["height"]		= l.fHoverHeight;
		h["amplitude"]	= l.fHoverAmplitude;
		h["hz"]			= l.fHoverHz;
		jl["hover"] = h;
	}
	jl["patterns"] = ORDERED_JSON::array();
	for (const BOSS_PATTERN_LOOK& p : l.vecPatterns)
	{
		ORDERED_JSON j;
		j["pattern"] = p.strPatternId;
		j["start"] = p.vecStart;
		if (!p.vecTeleport.empty())				j["teleport"] = p.vecTeleport;
		j["end"] = p.vecEnd;
		if (!p.strMoveClip.empty())				j["move"] = p.strMoveClip;
		if (p.isFaceCenter)						j["faceCenter"] = true;
		if (!p.vecUntargetableClips.empty())	j["untargetable"] = p.vecUntargetableClips;
		if (!p.strSyncHazard.empty())
		{
			ORDERED_JSON s;
			s["hazard"]	= p.strSyncHazard;
			s["clips"]	= p.vecSyncClips;
			s["clip"]	= p.strSyncClip;
			s["frame"]	= p.iSyncFrame;
			j["sync"] = s;
		}
		jl["patterns"].push_back(std::move(j));
	}
	r["look"] = jl;
	return Write_File(Path, r, "Save_BossFile", pOutError);
}

NS_END
