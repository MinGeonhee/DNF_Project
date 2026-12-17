#include "pch.h"
#include "PiuData.h"
#include "FloorSpace.h"
#include <cmath>

NS_BEGIN(Shared)

namespace
{
	// 원 장판 크기 (정규화). 가로지르기 뒤 맵 전체 원이 기준이고, 나머지 생성형 원(마름모·나선·플레이어 둘레·가시·잡기)은 그 0.75배.
	// 동시에 살아 있는 원끼리는 CIRCLE_GAP 이상 떨어뜨려 겹치지 않게 (겹치면 한 자리에서 두 번 맞음)
	constexpr float		FILL_RADIUS		= 120.f;
	constexpr float		CIRCLE_RADIUS	= FILL_RADIUS * 0.75f;		// 90
	constexpr float		CIRCLE_GAP		= 10.f;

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

	// 모든 순간이동 패턴의 앞부분 (원작은 걷기보다 순간이동 → 공격으로 이어지는 경우가 많다):
	// 사라짐 클립이 끝날 때까지 기다림 → 숨은 채 0.5~2초(방의 난수) → 순간이동 → 나타남 클립(appear2)이 끝난 뒤에 움직이거나 공격.
	// 클립 길이는 Data/Clip/Piu.clip.json(+ Action)과 맞춘 값. 툴에서 클립 시간을 크게 바꾸면 여기도 고친다 (서버는 클립 파일을 읽지 않음)
	constexpr uint32_t VANISH_MS		= 800;		// piu_vanish
	constexpr uint32_t APPEAR_MS		= 1180;		// piu_appear2
	constexpr uint32_t HIDE_MIN_MS		= 500;
	constexpr uint32_t HIDE_MAX_MS		= 2000;
	constexpr uint32_t TELEPORT_MS		= VANISH_MS;				// 숨은 시간만큼 뒤 액션이 전부 밀림 (WAIT_RANDOM_ACTION)
	constexpr uint32_t ACT_MS			= TELEPORT_MS + APPEAR_MS;	// 나타남이 끝난 시각 (숨은 시간 제외)

	// 사라짐 → 숨기 → 순간이동
	void Push_Teleport(PATTERN_DATA& p, MOVE_TARGET tTarget)
	{
		p.vecActions.push_back({ VANISH_MS, WAIT_RANDOM_ACTION{ HIDE_MIN_MS, HIDE_MAX_MS } });
		p.vecActions.push_back({ TELEPORT_MS, TELEPORT_ACTION{ tTarget } });
	}

	// P1 원기옥: 플레이어 옆으로 순간이동 → 마름모 6개가 보스 위 공중에서 차례로 가장 가까운 플레이어를 추적 → 고정 → 충돌
	PATTERN_DATA Make_P1()
	{
		PATTERN_DATA p{};
		p.strID = "P1_Wongiok";
		p.vecActions.push_back({ 0, LOG_ACTION{ "P1 원기옥" } });
		Push_Teleport(p, Target(MOVE_ANCHOR::NearestPlayerRandomSide, VEC2{ 260.f, 0.f }));
		constexpr uint32_t FIRST_MS = ACT_MS;		// 나타난 뒤 손을 들며(piu_cast) 하나씩
		for (int i = 0; i < 6; ++i)
		{
			SPAWN_HAZARD_ACTION a{};
			a.strPresetId = "piu_diamond_circle";
			a.eTrack = HAZARD_TRACK::Player;
			a.tSource = Target(MOVE_ANCHOR::Self, VEC2{ -150.f + 60.f * i, 0.f });
			a.fSourceHeight = 170.f + ((i % 2) ? 40.f : 0.f);
			p.vecActions.push_back({ FIRST_MS + 300u * i, a });
		}
		p.iLengthMs = FIRST_MS + 300 * 5 + 2000 + 300;      // 마지막 발 경고(2000)가 끝날 때까지
		return p;
	}

	// P6 순간이동: 플레이어 둘레에 원 8개 → 플레이어 옆으로 순간이동 → 추적 원(잡기 자리, 잡기는 [미구현])
	PATTERN_DATA Make_P6()
	{
		PATTERN_DATA p{};
		p.strID = "P6_Teleport";
		// 원 8개가 둘레에서 서로 겹치지 않는 반지름 : 이웃 중심 거리(현) 2R·sin(22.5도) >= 지름 + 여유
		const float RING_BURST_RADIUS = (CIRCLE_RADIUS * 2.f + CIRCLE_GAP) / (2.f * std::sin(PI / 8.f));
		p.vecActions.push_back({ 0, LOG_ACTION{ "P6 순간이동" } });
		// 숨어 있는 동안 플레이어 둘레 원이 터짐 → 그 뒤 플레이어 옆으로 나타나 잡기
		p.vecActions.push_back({ VANISH_MS, WAIT_RANDOM_ACTION{ HIDE_MIN_MS, HIDE_MAX_MS } });
		for (int i = 0; i < 8; ++i)
			p.vecActions.push_back({ VANISH_MS, Hazard_At("piu_ring_burst", Target(MOVE_ANCHOR::NearestPlayer, Floor_Circle(RING_BURST_RADIUS, 45.f * i))) });

		constexpr uint32_t APPEAR_AT_MS = VANISH_MS + 1200;		// 원(경고 1초)이 터진 뒤
		p.vecActions.push_back({ APPEAR_AT_MS, TELEPORT_ACTION{ Target(MOVE_ANCHOR::NearestPlayer, VEC2{ 140.f, 0.f }) } });

		SPAWN_HAZARD_ACTION grab{};
		grab.strPresetId = "piu_grab_circle";
		grab.eTrack = HAZARD_TRACK::Player;
		grab.tSource = Target(MOVE_ANCHOR::Self);
		p.vecActions.push_back({ APPEAR_AT_MS + 50, grab });
		p.iLengthMs = APPEAR_AT_MS + 50 + 1500 + 300;
		return p;
	}

	// P7 돌진: 플레이어와 조금 떨어진 옆으로 순간이동 → 빠르게 쫓으며 바닥을 찍음.
	// 가시는 보스 발밑이 아니라 보스 둘레 원(반지름 = 보스 크기의 약 3배) 안 무작위 위치에, 1초에 5개쯤 불규칙하게 솟음
	PATTERN_DATA Make_P7()
	{
		constexpr float		SPIKE_AREA_RADIUS	= 240.f;	// 정규화. 보스를 원 하나로 볼 때 반지름 80의 3배
		constexpr uint32_t	CHASE_MS			= ACT_MS;		// 나타남이 끝난 뒤에 달림
		constexpr uint32_t	CHASE_LENGTH_MS		= 2200;
		// 가시 사이 간격(ms). 평균 약 200ms(1초에 5개), 고정된 표라 매번 같은 리듬 (위치만 방의 난수)
		constexpr uint32_t	SPIKE_GAPS_MS[] = { 90, 260, 140, 310, 170, 220, 120, 280, 150, 240, 110 };

		PATTERN_DATA p{};
		p.strID = "P7_Rush";
		p.vecActions.push_back({ 0, LOG_ACTION{ "P7 돌진" } });
		Push_Teleport(p, Target(MOVE_ANCHOR::NearestPlayerRandomSide, VEC2{ 380.f, 0.f }));
		p.vecActions.push_back({ CHASE_MS, CHASE_ACTION{ 420.f, 60.f, CHASE_LENGTH_MS } });

		uint32_t iTimeMs = CHASE_MS;
		for (uint32_t iGapMs : SPIKE_GAPS_MS)
		{
			iTimeMs += iGapMs;
			// vOffset.fY = 최근 가시와 떨어질 거리 (지름 + 여유). 경고(0.7초) 동안 살아 있는 3~4개와 겹치지 않게
			p.vecActions.push_back({ iTimeMs, Hazard_At("piu_spike", Target(MOVE_ANCHOR::SelfRandom, VEC2{ SPIKE_AREA_RADIUS, CIRCLE_RADIUS * 2.f + CIRCLE_GAP })) });
		}
		p.vecActions.push_back({ CHASE_MS + CHASE_LENGTH_MS, STOP_MOVE_ACTION{} });
		p.iLengthMs = (std::max)(iTimeMs + 700, CHASE_MS + CHASE_LENGTH_MS) + 300;		// 마지막 가시 경고(700)까지
		return p;
	}

	// P8 땅에 숨기 (분석 8번, 영상 1:59~2:04): 사라짐 → 땅속 기둥 모습으로 천천히 플레이어를 쫓음 (피격 안 됨, 클라 판단)
	// → 보스를 따라다니는 큰 원이 가운데부터 차오름 → 다 차기 조금 전에 멈춰 모습을 드러내고 휘두르기(sweep)와 함께 크게 터짐.
	// 휘두르기를 터지는 순간에 맞추는 것은 클라 (CPiuArena PATTERN_LOOK 맞춤 클립)
	PATTERN_DATA Make_P8()
	{
		constexpr uint32_t	HIDE_MS			= VANISH_MS + 450;	// 사라짐 + 기둥으로 솟음(piu_hover_start 0.42초). 숨지 않고 바로 기둥
		constexpr uint32_t	CIRCLE_WARN_MS	= 5000;		// 원이 일정한 속도로 다 찰 때까지 (영상은 약 4초, 피할 시간을 조금 더 줌)
		// 원이 다 차기 1.6초 전에 추적을 멈춤. 클라는 터지기 약 1.3초 전(piu_hover_end 0.58초 + 휘두르기가 60번 그림까지 0.72초)부터
		// 모습을 드러내므로 그보다 먼저 멈춰야 동작 중에 미끄러지거나 돌아보지 않음. 두 클립 시간을 늘리면 여기도 늘린다
		constexpr uint32_t	CHASE_LOCK_MS	= 3400;
		constexpr float		CHASE_SPEED		= 70.f;		// 걷기(110)보다 느리게

		PATTERN_DATA p{};
		p.strID = "P8_Burrow";
		p.vecActions.push_back({ 0, LOG_ACTION{ "P8 땅에 숨기" } });
		p.vecActions.push_back({ HIDE_MS, CHASE_ACTION{ CHASE_SPEED, 0.f, CHASE_LOCK_MS } });

		SPAWN_HAZARD_ACTION circle{};
		circle.strPresetId = "piu_burrow_circle";
		circle.eTrack = HAZARD_TRACK::Boss;
		p.vecActions.push_back({ HIDE_MS, circle });
		p.vecActions.push_back({ HIDE_MS + CHASE_LOCK_MS, STOP_MOVE_ACTION{} });
		p.iLengthMs = HIDE_MS + CIRCLE_WARN_MS + 900;	// 터진 뒤 휘두르기가 끝날 때까지
		return p;
	}

	// P9 회오리: 맵 중앙으로 순간이동 → 바깥에서 안쪽으로 나선을 따라 원 장판.
	// 아르키메데스 나선 r = R0 - b·θ 위에서 이웃 중심 거리(현)가 SPACING이 되게 하나씩 놓는다. 한 바퀴에 SPACING만큼 안으로 들어오므로
	// 바퀴 사이도, 이웃끼리도 원 지름 + 여유만큼 떨어져 겹치지 않는다. 반지름이 SPACING보다 작아지면 가운데 원 하나로 끝
	PATTERN_DATA Make_P9()
	{
		constexpr float		START_RADIUS	= 340.f;					// 정규화
		constexpr float		SPACING			= CIRCLE_RADIUS * 2.f + CIRCLE_GAP;	// 원 지름 + 여유
		constexpr float		END_RADIUS		= SPACING;					// 이보다 안쪽은 가운데 원 하나로 (가운데와도 SPACING 떨어짐)
		constexpr float		TURN_GAP		= SPACING / (PI * 2.f);	// θ 1 라디안마다 줄어드는 반지름
		constexpr uint32_t	FIRST_MS		= TELEPORT_MS + 400;		// 나타나는 동안 바깥부터 (보스는 움직이지 않음)
		constexpr uint32_t	STEP_MS			= 120;

		PATTERN_DATA p{};
		p.strID = "P9_Spiral";
		p.vecActions.push_back({ 0, LOG_ACTION{ "P9 회오리" } });
		Push_Teleport(p, Target(MOVE_ANCHOR::MapCenter));

		uint32_t iTimeMs = FIRST_MS;
		float fAngle = -PI * 0.5f;		// 화면 위쪽에서 시작
		float fRadius = START_RADIUS;
		while (fRadius > END_RADIUS)
		{
			p.vecActions.push_back({ iTimeMs, Hazard_At("piu_spiral_circle",
				Target(MOVE_ANCHOR::MapCenter, Floor_Circle(fRadius, fAngle * 180.f / PI))) });
			// 현의 길이가 SPACING이 되는 각도만큼 진행 (반지름이 작을수록 각도가 커짐)
			const float fStep = 2.f * std::asin((std::min)(1.f, SPACING / (2.f * fRadius)));
			fAngle += fStep;
			fRadius -= TURN_GAP * fStep;
			iTimeMs += STEP_MS;
		}
		p.vecActions.push_back({ iTimeMs, Hazard_At("piu_spiral_circle", Target(MOVE_ANCHOR::MapCenter)) });	// 마지막 가운데
		p.iLengthMs = iTimeMs + 1000 + 300;
		return p;
	}

	// P10 가로지르기 (분석 10번, 영상 2:11~2:23): 맵 밖(플레이어 깊이)에서 가로 장판이 차면 반대편 맵 밖까지 가로지름
	// → 지나간 띠 밖 맵 전체에 큰 원이 깔려 한 번에 터짐 → 터지자마자 반대 방향으로 다시. 화면 밖이라 사이 동작이 없음
	// → 끝나면 플레이어 옆으로 나타남 (클라: 맵 밖 순간이동은 바로 돌진 클립, 맵 안은 나타남 클립)
	PATTERN_DATA Make_P10()
	{
		constexpr int		RUN_COUNT		= 2;		// 분석: 연속 2번, 좌우 번갈아
		constexpr float		OFF_MAP			= 160.f;	// 격자 끝에서 바깥으로 (화면 밖에서 나타나고 사라짐)
		constexpr uint32_t	LANE_WARN_MS	= 2000;		// 가로 장판이 다 찰 때까지
		constexpr uint32_t	DASH_MS			= 650;		// 맵 밖 → 맵 밖 (약 1620픽셀)
		constexpr float		DASH_SPEED		= 2600.f;
		constexpr uint32_t	FILL_WARN_MS	= 900;		// piu_dash_fill 경고 (프리셋과 같게)
		constexpr float		LANE_HALF_DEPTH	= 75.f;		// 띠 절반 = 세로 3칸 (월드). 프리셋 fHalfWidth 는 이 값의 정규화
		constexpr float		FILL_SPACING	= FILL_RADIUS * 2.f + CIRCLE_GAP;	// 원 중심 간격 = 지름 + 여유 (겹치지 않게. 줄은 반 칸씩 엇갈려 빈틈을 줄임)

		PATTERN_DATA p{};
		p.strID = "P10_Dash";
		p.vecActions.push_back({ 0, LOG_ACTION{ "P10 가로지르기" } });

		// 사라짐 → 숨기 → 맵 밖 (무작위 쪽, 플레이어 깊이)
		p.vecActions.push_back({ VANISH_MS, WAIT_RANDOM_ACTION{ HIDE_MIN_MS, HIDE_MAX_MS } });
		uint32_t iRunMs = TELEPORT_MS;
		for (int iRun = 0; iRun < RUN_COUNT; ++iRun)
		{
			// 첫 번째는 무작위 쪽 맵 밖, 그 다음은 지금 선 맵 밖에서 깊이만 맞춤 (보이지 않으므로 순간이동)
			TELEPORT_ACTION tStart{ Target((iRun == 0) ? MOVE_ANCHOR::RandomSideAtPlayer : MOVE_ANCHOR::SelfAtPlayerDepth,
				VEC2{ (iRun == 0) ? -OFF_MAP : 0.f, 0.f }), true };
			p.vecActions.push_back({ iRunMs, tStart });

			SPAWN_HAZARD_ACTION lane{};
			lane.strPresetId = "piu_dash_lane";
			lane.tPos = Target(MOVE_ANCHOR::Self);
			lane.tTarget = Target(MOVE_ANCHOR::OppositeSide, VEC2{ -OFF_MAP, 0.f });
			p.vecActions.push_back({ iRunMs + 50, lane });

			const uint32_t iDashMs = iRunMs + 50 + LANE_WARN_MS;
			MOVE_TO_ACTION tDash{ Target(MOVE_ANCHOR::OppositeSide, VEC2{ -OFF_MAP, 0.f }), DASH_SPEED, DASH_MS + 200, true };
			p.vecActions.push_back({ iDashMs, tDash });

			// 지나간 띠 밖 전체. 띠에 닿지 않게 첫 줄 = 띠 절반 + 원 반지름(깊이)
			const uint32_t iFillMs = iDashMs + DASH_MS;
			p.vecActions.push_back({ iFillMs, FILL_HAZARD_ACTION{ "piu_dash_fill", FILL_SPACING,
				LANE_HALF_DEPTH + From_FloorSpace(VEC2{ 0.f, FILL_RADIUS }).fY } });

			iRunMs = iFillMs + FILL_WARN_MS + 50;		// 터지자마자 다음
		}

		// 플레이어 옆으로 나타나며 끝
		p.vecActions.push_back({ iRunMs, TELEPORT_ACTION{ Target(MOVE_ANCHOR::NearestPlayerRandomSide, VEC2{ 260.f, 0.f }) } });
		p.iLengthMs = iRunMs + APPEAR_MS + 300;
		return p;
	}

	// P11 찌르기 (분석 11번 뒷부분): 플레이어 깊이의 벽으로 순간이동 → 앞으로 찌름 → 균열이 먼저 땅을 가로지르고
	// 그 자리에서 기둥이 차례로 터짐. 경고 장판 없이 터질 때만 판정 (이펙트가 경고 역할)
	PATTERN_DATA Make_P11()
	{
		constexpr uint32_t	STAB_MS			= ACT_MS + 450;		// 나타남 뒤 찌르기(piu_rush)가 앞으로 뻗는 때
		constexpr int		PILLAR_COUNT	= 13;
		constexpr float		PILLAR_STEP_X	= 85.f;
		constexpr uint32_t	PILLAR_STEP_MS	= 55;
		constexpr int		CRACK_EVERY		= 4;		// 균열 그림은 길어서 기둥 4개마다 하나

		PATTERN_DATA p{};
		p.strID = "P11_Stab";
		p.vecActions.push_back({ 0, LOG_ACTION{ "P11 찌르기" } });
		Push_Teleport(p, Target(MOVE_ANCHOR::RandomSideAtPlayer, VEC2{ 150.f, 0.f }));
		for (int i = 0; i < PILLAR_COUNT; ++i)
		{
			const char* pPreset = (i % CRACK_EVERY == 0) ? "piu_stab_pillar_crack" : "piu_stab_pillar";
			p.vecActions.push_back({ STAB_MS + PILLAR_STEP_MS * i,
				Hazard_At(pPreset, Target(MOVE_ANCHOR::SelfTowardCenter, VEC2{ 110.f + PILLAR_STEP_X * i, 0.f })) });
		}
		p.iLengthMs = STAB_MS + PILLAR_STEP_MS * (PILLAR_COUNT - 1) + 450 + 500;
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
	diamond.fRadius = CIRCLE_RADIUS;
	diamond.iTrackMs = 1000;
	diamond.iWarnMs = 2000;
	diamond.fDamage = 80.f;
	diamond.eFill = HAZARD_FILL::InsideOut;
	diamond.strVisualId = "circle";
	diamond.strImpactEffectId = "bottomboom";     // 마름모가 바닥에 닿는 순간
	vecPresets.push_back(diamond);

	HAZARD_PRESET ringBurst{};              // P6: 플레이어 둘레 원
	ringBurst.strId = "piu_ring_burst";
	ringBurst.eKind = HAZARD_KIND::Circle;
	ringBurst.fRadius = CIRCLE_RADIUS;
	ringBurst.iWarnMs = 1000;
	ringBurst.fDamage = 60.f;
	ringBurst.strVisualId = "circle";
	vecPresets.push_back(ringBurst);

	HAZARD_PRESET grab{};                   // P6: 추적 원 (잡기 자리). 다 차고 조금 뒤 판정
	grab.strId = "piu_grab_circle";
	grab.eKind = HAZARD_KIND::Circle;
	grab.fRadius = CIRCLE_RADIUS;
	grab.iTrackMs = 900;
	grab.iWarnMs = 1500;
	grab.fDamage = 100.f;
	grab.strVisualId = "circle";
	vecPresets.push_back(grab);

	HAZARD_PRESET spike{};                  // P7: 보스 둘레 무작위 가시
	spike.strId = "piu_spike";
	spike.eKind = HAZARD_KIND::Circle;
	spike.fRadius = CIRCLE_RADIUS;
	spike.iWarnMs = 700;
	spike.fDamage = 50.f;
	spike.strVisualId = "circle";
	spike.strImpactEffectId = "bottomboom";        // [임시] 가시 그림 대신
	vecPresets.push_back(spike);

	HAZARD_PRESET burrow{};                 // P8: 보스를 따라다니는 큰 원. 추적을 멈춘 뒤 다 차면 크게 터짐
	burrow.strId = "piu_burrow_circle";
	burrow.eKind = HAZARD_KIND::Circle;
	burrow.fRadius = 450.f;                 // 영상은 화면 거의 전체. 맵(1300)이 좁아 양 끝으로 피할 자리를 남김
	burrow.iWarnMs = 5000;                  // Make_P8 CIRCLE_WARN_MS 와 같게
	burrow.iTrackMs = 3400;                 // Make_P8 CHASE_LOCK_MS 와 같게
	burrow.eFill = HAZARD_FILL::Steady;     // 처음부터 끝까지 일정하게 참 (두 단계로 나누면 고정 뒤 갑자기 빨라짐)
	burrow.fDamage = 150.f;
	burrow.strVisualId = "circle";
	burrow.strImpactEffectId = "bottomboom";
	vecPresets.push_back(burrow);

	HAZARD_PRESET spiral{};                 // P9: 나선
	spiral.strId = "piu_spiral_circle";
	spiral.eKind = HAZARD_KIND::Circle;
	spiral.fRadius = CIRCLE_RADIUS;
	spiral.iWarnMs = 1000;
	spiral.fDamage = 60.f;
	spiral.strVisualId = "circle";
	vecPresets.push_back(spiral);

	HAZARD_PRESET lane{};                   // P10: 맵 밖에서 맵 밖까지 가로 장판. 다 차는 순간부터 돌진이 지나가는 동안 판정
	lane.strId = "piu_dash_lane";
	lane.eKind = HAZARD_KIND::Line;
	lane.fHalfWidth = To_FloorSpace(VEC2{ 0.f, 75.f }).fY;	// 세로 3칸 반경 (월드 75, Make_P10 LANE_HALF_DEPTH)
	lane.iWarnMs = 2000;
	lane.iActiveMs = 650;
	lane.fDamage = 90.f;
	lane.eFill = HAZARD_FILL::InsideOut;    // 가운데 줄에서 위아래로 참
	lane.strVisualId = "box";
	vecPresets.push_back(lane);

	HAZARD_PRESET fill{};                   // P10: 지나간 띠 밖 맵 전체에 깔려 한 번에 터지는 원
	fill.strId = "piu_dash_fill";
	fill.eKind = HAZARD_KIND::Circle;
	fill.fRadius = FILL_RADIUS;             // 나머지 생성형 원의 기준 (그것들은 0.75배)
	fill.iWarnMs = 900;                     // Make_P10 FILL_WARN_MS
	fill.fDamage = 70.f;
	fill.strVisualId = "circle";
	fill.strImpactEffectId = "bottomboom";
	vecPresets.push_back(fill);

	HAZARD_PRESET pillar{};                 // P11: 찌르기 기둥. 경고 없이 터질 때만 판정
	pillar.strId = "piu_stab_pillar";
	pillar.eKind = HAZARD_KIND::Circle;
	pillar.fRadius = 85.f;                  // 기둥 간격(85)보다 넓게 겹쳐 띠처럼 (깊이로는 약 ±25픽셀)
	pillar.iWarnMs = 450;
	pillar.fDamage = 80.f;
	pillar.strVisualId = HAZARD_VISUAL_NONE;
	pillar.strImpactEffectId = "bottomboom";
	vecPresets.push_back(pillar);

	HAZARD_PRESET pillarCrack = pillar;     // P11: 균열 그림이 같이 나오는 기둥 (생길 때 균열)
	pillarCrack.strId = "piu_stab_pillar_crack";
	pillarCrack.strSpawnEffectId = "dashcrack";
	vecPresets.push_back(pillarCrack);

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
	tData.iRepositionMinMs = 500;      // 패턴마다 순간이동으로 시작하므로 걷는 시간은 짧게
	tData.iRepositionMaxMs = 1000;
	tData.iRecoverMs = 600;            // 끝 동작(piu_stab_end 0.56초 등)이 끝날 때까지 서 있음
	tData.vFootSize = VEC2{ 80.f, 30.f };

	tData.vecPatterns = { Make_P1(), Make_P6(), Make_P7(), Make_P8(), Make_P9(), Make_P10(), Make_P11() };

	// 큰 것(P1, P8, P9, P10)과 중간(P6, P7, P11)이 번갈아 나오게 (같은 카테고리 연속 없음)
	tData.vecEntries = {
		Entry("P1_Wongiok",  PATTERN_CATEGORY::Strong),
		Entry("P8_Burrow",   PATTERN_CATEGORY::Strong),
		Entry("P9_Spiral",   PATTERN_CATEGORY::Strong),
		Entry("P10_Dash",    PATTERN_CATEGORY::Strong),
		Entry("P6_Teleport", PATTERN_CATEGORY::Medium),
		Entry("P7_Rush",     PATTERN_CATEGORY::Medium),
		Entry("P11_Stab",    PATTERN_CATEGORY::Medium),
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
