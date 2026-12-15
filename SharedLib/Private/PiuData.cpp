#include "pch.h"
#include "PiuData.h"
#include "FloorSpace.h"
#include <cmath>

NS_BEGIN(Shared)

namespace
{
	constexpr int32_t   GRID_WIDTH = 48;
	constexpr int32_t   GRID_HEIGHT = 14;
	constexpr float     TILE = 25.f;

	// 정규화 바닥 공간의 원 위 점 → 월드 오프셋 (화면에서 고르게 보이게)
	VEC2 Floor_Circle(float fRadius, float fAngleDeg)
	{
		const float fRad = Deg_To_Rad(fAngleDeg);
		return From_FloorSpace(VEC2{ std::cos(fRad) * fRadius, std::sin(fRad) * fRadius });
	}

	MOVE_TARGET Target(MOVE_ANCHOR eAnchor, VEC2 vOffset = {})
	{
		return MOVE_TARGET{ eAnchor, vOffset };
	}

	SPAWN_HAZARD_ACTION Hazard_At(const char* pPreset, MOVE_TARGET tPos)
	{
		SPAWN_HAZARD_ACTION a{};
		a.strPresetId = pPreset;
		a.tPos = tPos;
		return a;
	}

	// P1 원기옥: 마름모 6개가 보스 위 공중에서 차례로 가장 가까운 플레이어를 추적 → 고정 → 충돌
	PATTERN_DATA Make_P1()
	{
		PATTERN_DATA p{};
		p.strID = "P1_Wongiok";
		p.vecActions.push_back({ 0, LOG_ACTION{ "P1 원기옥" } });
		for (int i = 0; i < 6; ++i)
		{
			SPAWN_HAZARD_ACTION a{};
			a.strPresetId = "piu_diamond_circle";
			a.eTrack = HAZARD_TRACK::Player;
			a.tSource = Target(MOVE_ANCHOR::Self, VEC2{ -150.f + 60.f * i, 0.f });
			a.fSourceHeight = 170.f + ((i % 2) ? 40.f : 0.f);
			p.vecActions.push_back({ static_cast<uint32_t>(600 + 300 * i), a });
		}
		p.iLengthMs = 600 + 300 * 5 + 2000 + 300;      // 마지막 발 경고(2000)가 끝날 때까지
		return p;
	}

	// P6 순간이동: 플레이어 둘레에 원 8개 → 플레이어 옆으로 순간이동 → 추적 원(잡기 자리, 잡기는 [미구현])
	PATTERN_DATA Make_P6()
	{
		PATTERN_DATA p{};
		p.strID = "P6_Teleport";
		p.vecActions.push_back({ 0, LOG_ACTION{ "P6 순간이동" } });
		for (int i = 0; i < 8; ++i)
			p.vecActions.push_back({ 200, Hazard_At("piu_ring_burst", Target(MOVE_ANCHOR::NearestPlayer, Floor_Circle(170.f, 45.f * i))) });

		p.vecActions.push_back({ 1400, TELEPORT_ACTION{ Target(MOVE_ANCHOR::NearestPlayer, VEC2{ 140.f, 0.f }) } });

		SPAWN_HAZARD_ACTION grab{};
		grab.strPresetId = "piu_grab_circle";
		grab.eTrack = HAZARD_TRACK::Player;
		grab.tSource = Target(MOVE_ANCHOR::Self);
		p.vecActions.push_back({ 1450, grab });
		p.iLengthMs = 1450 + 1500 + 300;
		return p;
	}

	// P7 돌진: 빠르게 가장 가까운 플레이어를 쫓으며 발밑에 원 장판을 계속 남김
	PATTERN_DATA Make_P7()
	{
		PATTERN_DATA p{};
		p.strID = "P7_Rush";
		p.vecActions.push_back({ 0, LOG_ACTION{ "P7 돌진" } });
		p.vecActions.push_back({ 0, CHASE_ACTION{ 420.f, 60.f, 2100 } });
		for (int i = 0; i < 7; ++i)
			p.vecActions.push_back({ static_cast<uint32_t>(150 + 300 * i), Hazard_At("piu_stomp_circle", Target(MOVE_ANCHOR::Self)) });
		p.vecActions.push_back({ 2100, STOP_MOVE_ACTION{} });
		p.iLengthMs = 150 + 300 * 6 + 800 + 300;
		return p;
	}

	// P9 회오리: 맵 중앙으로 순간이동 → 바깥에서 안쪽으로 나선 모양 원 장판
	PATTERN_DATA Make_P9()
	{
		PATTERN_DATA p{};
		p.strID = "P9_Spiral";
		p.vecActions.push_back({ 0, LOG_ACTION{ "P9 회오리" } });
		p.vecActions.push_back({ 0, TELEPORT_ACTION{ Target(MOVE_ANCHOR::MapCenter) } });
		constexpr int COUNT = 14;
		for (int i = 0; i < COUNT; ++i)
		{
			const float fRadius = 330.f - 21.f * i;       // 바깥 → 안쪽 (정규화)
			const float fAngle = -90.f + 52.f * i;
			p.vecActions.push_back({ static_cast<uint32_t>(300 + 130 * i),
				Hazard_At("piu_spiral_circle", Target(MOVE_ANCHOR::MapCenter, Floor_Circle(fRadius, fAngle))) });
		}
		p.iLengthMs = 300 + 130 * (COUNT - 1) + 1000 + 300;
		return p;
	}

	PATTERN_ENTRY Entry(const char* pId, PATTERN_CATEGORY eCategory, uint32_t iWeight = 1)
	{
		PATTERN_ENTRY e{};
		e.strPatternID = pId;
		e.eCategory = eCategory;
		e.iWeight = iWeight;
		return e;
	}
}

std::vector<HAZARD_PRESET> Make_PiuHazardPresets()
{
	std::vector<HAZARD_PRESET> vecPresets;

	HAZARD_PRESET diamond{};                // P1: 안쪽 원이 차는 동안 추적, 바깥 원이 차면 마름모 충돌
	diamond.strId = "piu_diamond_circle";
	diamond.eKind = HAZARD_KIND::Circle;
	diamond.fRadius = 60.f;
	diamond.iTrackMs = 1000;
	diamond.iWarnMs = 2000;
	diamond.fDamage = 80.f;
	diamond.eFill = HAZARD_FILL::InsideOut;
	diamond.strVisualId = "circle";
	vecPresets.push_back(diamond);

	HAZARD_PRESET ringBurst{};              // P6: 플레이어 둘레 원
	ringBurst.strId = "piu_ring_burst";
	ringBurst.eKind = HAZARD_KIND::Circle;
	ringBurst.fRadius = 70.f;
	ringBurst.iWarnMs = 1000;
	ringBurst.fDamage = 60.f;
	ringBurst.strVisualId = "circle";
	vecPresets.push_back(ringBurst);

	HAZARD_PRESET grab{};                   // P6: 추적 원 (잡기 자리). 다 차고 조금 뒤 판정
	grab.strId = "piu_grab_circle";
	grab.eKind = HAZARD_KIND::Circle;
	grab.fRadius = 50.f;
	grab.iTrackMs = 900;
	grab.iWarnMs = 1500;
	grab.fDamage = 100.f;
	grab.strVisualId = "circle";
	vecPresets.push_back(grab);

	HAZARD_PRESET stomp{};                  // P7: 돌진 발밑
	stomp.strId = "piu_stomp_circle";
	stomp.eKind = HAZARD_KIND::Circle;
	stomp.fRadius = 75.f;
	stomp.iWarnMs = 800;
	stomp.fDamage = 50.f;
	stomp.strVisualId = "circle";
	vecPresets.push_back(stomp);

	HAZARD_PRESET spiral{};                 // P9: 나선
	spiral.strId = "piu_spiral_circle";
	spiral.eKind = HAZARD_KIND::Circle;
	spiral.fRadius = 65.f;
	spiral.iWarnMs = 1000;
	spiral.fDamage = 60.f;
	spiral.strVisualId = "circle";
	vecPresets.push_back(spiral);

	return vecPresets;
}

std::vector<PICKUP_PRESET> Make_PiuPickupPresets()
{
	PICKUP_PRESET orb{};
	orb.strId = "blood_orb";
	orb.fRadius = 30.f;
	orb.iLifeMs = 4000;
	orb.eEffect = PICKUP_EFFECT::HealPercent;
	orb.fEffectValue = 10.f;
	orb.fFloatHeight = 45.f;
	orb.strVisualId = "bloodball_loop";
	return { orb };
}

BOSS_DATA Make_PiuBossData()
{
	BOSS_DATA tData{};
	tData.strId = "cursed_piu";
	tData.fMaxHp = 20000.f;
	tData.fWalkSpeed = 110.f;
	tData.fApproachDist = 160.f;
	tData.iRepositionMinMs = 800;
	tData.iRepositionMaxMs = 1500;
	tData.vFootSize = VEC2{ 80.f, 30.f };

	tData.vecPatterns = { Make_P1(), Make_P6(), Make_P7(), Make_P9() };

	// 큰 것(P1, P9)과 중간(P6, P7)이 번갈아 나오게 (같은 카테고리 연속 없음)
	tData.vecEntries = {
		Entry("P1_Wongiok",  PATTERN_CATEGORY::Strong),
		Entry("P9_Spiral",   PATTERN_CATEGORY::Strong),
		Entry("P6_Teleport", PATTERN_CATEGORY::Medium),
		Entry("P7_Rush",     PATTERN_CATEGORY::Medium),
	};

	PAIN_GIMMICK_DATA pain{};
	pain.iFirstDelayMs = 6000;
	pain.iIntervalMs = 18000;
	pain.fDrainPercent = 10.f;
	pain.strOrbPresetId = "blood_orb";
	pain.fScatterMin = 70.f;
	pain.fScatterMax = 130.f;
	pain.iMaxGauge = 3;
	pain.fSlowRatio = 0.5f;
	pain.iDebuffMs = 5000;
	pain.iMashCount = 20;
	tData.optPainGimmick = pain;

	return tData;
}

std::optional<CTileGrid> Make_PiuTestGrid()
{
	std::vector<uint8_t> vecFlags(static_cast<size_t>(GRID_WIDTH) * GRID_HEIGHT, CTileGrid::TILE_WALKABLE);
	return CTileGrid::Create(VEC2{ 0.f, 0.f }, TILE, GRID_WIDTH, GRID_HEIGHT, std::move(vecFlags));
}

VEC2 Get_PiuSpawnPos()
{
	return VEC2{ GRID_WIDTH * TILE * 0.5f, GRID_HEIGHT * TILE * 0.5f };
}

VEC2 Get_PiuPlayerStartPos(uint8_t iSlot)
{
	return VEC2{ 300.f + 120.f * iSlot, GRID_HEIGHT * TILE * 0.5f };
}

std::optional<PIU_ROOM> Make_PiuRoom(MAP_DATA tMap, std::string* pOutError)
{
	auto Fail = [pOutError](const std::string& strId)
	{
		if (pOutError)
			*pOutError = "Make_PiuRoom Failed, missing spawn. id: " + strId;
		return std::nullopt;
	};

	const std::optional<VEC2> optBoss = Find_Spawn(tMap, PIU_SPAWN_BOSS);
	if (!optBoss)
		return Fail(PIU_SPAWN_BOSS);

	std::array<VEC2, MAX_PLAYERS> arrStart{};
	for (uint8_t i = 0; i < MAX_PLAYERS; ++i)
	{
		const std::string strId = std::string(PIU_SPAWN_PLAYER_PREFIX) + std::to_string(i);
		const std::optional<VEC2> optStart = Find_Spawn(tMap, strId);
		if (!optStart)
			return Fail(strId);
		arrStart[i] = *optStart;
	}

	return PIU_ROOM{ std::move(tMap), *optBoss, arrStart };
}

std::optional<PIU_ROOM> Load_PiuRoom(const std::filesystem::path& Path, std::string* pOutError)
{
	std::optional<MAP_DATA> optMap = Load_Map(Path, pOutError);
	if (!optMap)
		return std::nullopt;
	return Make_PiuRoom(std::move(*optMap), pOutError);
}

NS_END
