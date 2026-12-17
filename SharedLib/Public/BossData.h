#pragma once
#include <cmath>
#include <cstdint>
#include <vector>
#include <string>
#include <optional>
#include "PatternData.h"
#include "CPatternSelector.h"
#include "SharedMath.h"

NS_BEGIN(Shared)

// 피우 기믹 (D38): 일정 시간마다 플레이어마다 HP를 빼앗아 구슬로 떨어뜨린다.
// 아무도 못 주운 구슬은 보스가 흡수해 게이지("스며드는 고통")가 오르고, 다 차면 둔화 + 연타 해제
struct PAIN_GIMMICK_DATA
{
	uint32_t    iFirstDelayMs{ 0 };     // 전투 시작 후 첫 흡수까지
	uint32_t    iIntervalMs{ 0 };       // 흡수 주기 (0이면 생성 실패)
	uint32_t    iIntervalMaxMs{ 0 };    // > iIntervalMs 면 주기를 [iIntervalMs, iIntervalMaxMs] 에서 매번 무작위 (방의 난수)
	float       fDrainPercent{ 10.f };  // 플레이어마다 빼앗는 HP %
	std::string strOrbPresetId;         // 줍기 프리셋 ID (회복 효과는 프리셋에 있다)
	float       fScatterMin{ 0.f };     // 떨어질 자리: 플레이어에서 이 거리 범위 (정규화 바닥 공간)
	float       fScatterMax{ 0.f };
	uint32_t    iMaxGauge{ 3 };         // 게이지 칸 수
	float       fSlowRatio{ 0.5f };     // 다 차면: 이동 속도 배율
	uint32_t    iDebuffMs{ 0 };         // 연타를 못 하면 이 시간 뒤 풀림
	uint32_t    iMashCount{ 0 };        // 연타 횟수
};

// 패턴과 상관없이 전투 중 주기적으로 장판을 만듦 (피우 마름모 투사체). 그로기·사망 중에는 쉬고, 패턴이 끊겨도 취소되지 않음
//  주기 : 처음 iFirstDelayMs 뒤, 그다음은 [iIntervalMinMs, iIntervalMaxMs] 무작위. 한 번에 iCount 개를 iStepMs(~iStepMaxMs 무작위) 간격으로
//  i 번째는 출발점이 vSourceStep × i 만큼 옮겨지고, 출발 높이는 vecSourceHeights 를 돌아가며 (비면 tSpawn 값)
//  패턴 연동 : vecOnPatternCategories 가 있으면 주기 대신, 그 분류의 패턴이 시작될 때 fChance 확률로 iFirstDelayMs 뒤 한 무더기
struct AMBIENT_SPAWN_DATA
{
	SPAWN_HAZARD_ACTION		tSpawn;
	uint32_t				iFirstDelayMs{ 0 };
	uint32_t				iIntervalMinMs{ 0 };
	uint32_t				iIntervalMaxMs{ 0 };
	uint32_t				iCount{ 1 };
	uint32_t				iStepMs{ 0 };
	uint32_t				iStepMaxMs{ 0 };		// > iStepMs 면 무더기 안 간격을 [iStepMs, iStepMaxMs] 에서 하나씩 무작위
	VEC2					vSourceStep{};
	std::vector<float>		vecSourceHeights;
	std::vector<PATTERN_CATEGORY>	vecOnPatternCategories;	// 비면 주기 모드
	float					fChance{ 1.f };					// 패턴 연동일 때 나올 확률 (0~1)
	uint32_t				iRerollMs{ 0 };					// > 0 이면 같은 패턴이 이만큼 더 이어질 때마다 확률을 다시 굴림 (긴 패턴)
};

// 줄기 끊기 (피우 "가혹한 고통"): 패턴 시간표가 strSignal 신호를 보내면 회차를 iCycles 번 돈다.
//  회차 (iCycleMs 마다) : 기둥(줍기 물체 strPillarPickup, 공유)을 vecPillars 자리에 만든다.
//   모두 깨면 마지막 기둥 자리에 쉴드 구슬(strShieldPickup, 누가 주워도 모두 쉴드) + 플레이어마다 고정점에서 이어진 줄기가 생김
//   회차 시작 iJudgeMs 뒤 판정 : 쉴드가 없는 플레이어는 즉사. 그 순간 플레이어 줄기(고정점–플레이어 선분)에 닿은 X 의 보스 줄기가 끊김
//  보스 줄기가 다 끊기면 그로기 iGroggyMs (패턴이 끊김). 회차가 끝날 때까지 못 끊으면 그로기 없이 패턴이 끝남
//  좌표 : 화면 평면 = (방 x, 방 y − 높이). 보스 줄기는 화면에 그려진 대로 판정한다 (줄기가 공중에 있음)
struct TETHER_LINE
{
	float		fAngleDeg{ 0.f };		// 화면 방향 (0 = 오른쪽, 90 = 위)
	float		fMarkDist{ 0.f };		// 원점에서 X 까지 (화면 픽셀)
	float		fLength{ 0.f };			// 그리는 길이 (화면 픽셀). 0 = 그림 길이 그대로
};

struct TETHER_TRIAL_DATA
{
	std::string					strSignal;					// 이 신호로 시작 (SIGNAL_ACTION)
	uint32_t					iCycles{ 1 };
	uint32_t					iCycleMs{ 0 };				// 회차 시작 사이
	uint32_t					iJudgeMs{ 0 };				// 회차 시작에서 판정까지 (< iCycleMs)
	std::string					strPillarPickup;			// 기둥 = 닿으면 깨지는 줍기 물체
	std::vector<VEC2>			vecPillars;					// 기둥 자리 (방 좌표 바닥)
	std::string					strShieldPickup;			// 쉴드 구슬 (마지막 기둥 자리)
	VEC2						vOrigin{};					// 보스 줄기 원점 : 보스 발밑에서 (x 오른쪽, y 위) 화면 픽셀
	std::vector<TETHER_LINE>	vecLines;					// 보스 줄기 (최대 8)
	float						fMarkRadius{ 0.f };			// X 반지름 (화면 픽셀). 플레이어 줄기가 이 안을 지나면 끊김
	std::vector<VEC2>			vecAnchors;					// 플레이어 줄기 고정점 (화면 평면). 첫 회차는 난수, 그다음은 차례로
	uint32_t					iGroggyMs{ 0 };
	// 그리기 (클라만, 이펙트 표 ID)
	std::string					strLineEffect;				// 보스 줄기 (뻗기 → 반복, 끊기면 stopEffect)
	std::string					strTetherEffect;			// 플레이어 줄기 (고정점에서 플레이어까지 늘림)
	std::string					strShieldEffect;			// 쉴드가 있는 플레이어 몸
};

inline constexpr uint32_t TETHER_MAX_LINES = 8;

// 화면 평면 점 (방 x, 방 y − 높이)
inline VEC2 To_ScreenPlane(VEC2 vFloor, float fHeight)		{ return VEC2{ vFloor.fX, vFloor.fY - fHeight }; }
// 보스 줄기 원점 (화면 평면)
inline VEC2 Get_TetherOrigin(const TETHER_TRIAL_DATA& t, VEC2 vBossFloor)	{ return VEC2{ vBossFloor.fX + t.vOrigin.fX, vBossFloor.fY - t.vOrigin.fY }; }
// i 번째 보스 줄기의 X 자리 (화면 평면. 화면 y 는 아래가 + 라 sin 을 뒤집음)
inline VEC2 Get_TetherMark(const TETHER_TRIAL_DATA& t, VEC2 vOrigin, size_t i)
{
	const float fRad = t.vecLines[i].fAngleDeg * 3.14159265f / 180.f;
	return VEC2{ vOrigin.fX + std::cos(fRad) * t.vecLines[i].fMarkDist, vOrigin.fY - std::sin(fRad) * t.vecLines[i].fMarkDist };
}
// 플레이어 줄기(vAnchor–vPlayer 선분)가 X(vMark 둘레 fRadius) 안을 지나는가. 서버 판정과 클라 안내 표시가 같은 함수를 쓴다
inline bool Is_TetherTouchingMark(VEC2 vAnchor, VEC2 vPlayer, VEC2 vMark, float fRadius)
{
	const VEC2	vSeg	= vPlayer - vAnchor;
	const float	fLenSq	= vSeg.Dot(vSeg);
	float		fT		= fLenSq > 0.f ? (vMark - vAnchor).Dot(vSeg) / fLenSq : 0.f;
	fT = fT < 0.f ? 0.f : (fT > 1.f ? 1.f : fT);
	const VEC2	vDiff	= vMark - (vAnchor + vSeg * fT);
	return vDiff.Dot(vDiff) <= fRadius * fRadius;
}

// 보스 데이터 JSON 하나
struct BOSS_DATA
{
	std::string                 strId;
	float                       fMaxHp{ 0.f };
	float						fWalkSpeed{ 0.f };			// 재정비 중 걷는 속도
	float						fApproachDist{ 0.f };		// 이만큼 가까우면 멈춤
	uint32_t                    iRepositionMinMs{ 0 };      // 패턴 사이 대기 범위
	uint32_t                    iRepositionMaxMs{ 0 };
	uint32_t                    iRecoverMs{ 0 };            // 패턴이 끝나고 걷기 시작할 때까지 서 있는 시간 (끝 동작 클립 길이)
	std::vector<PATTERN_DATA>   vecPatterns;                // 시간표들
	std::vector<PATTERN_ENTRY>  vecEntries;                 // 선택 정보들
	VEC2						vFootSize{};				// 발 밑 박스 사이즈

	// 기믹 부품 (D28 조합). 없는 보스는 비워 둔다
	std::optional<PAIN_GIMMICK_DATA> optPainGimmick;
	std::vector<AMBIENT_SPAWN_DATA>  vecAmbientSpawns;          // 패턴과 상관없이 전투 내내 주기적으로 생기는 장판 (피우 마름모)
	std::optional<TETHER_TRIAL_DATA> optTetherTrial;            // 줄기 끊기 (피우 가혹한 고통)
};

NS_END