#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <optional>
#include <variant>
#include <algorithm>
#include "RoomTypes.h"
#include "HazardData.h"
#include "SharedMath.h"

NS_BEGIN(Shared)

struct LOG_ACTION
{
	std::string strText;
};

/////////////////
// Move Action //
/////////////////
#pragma region About Move
enum class MOVE_ANCHOR : uint8_t
{
	World,          // vOffset이 그대로 월드 좌표
	NearestPlayer,  // 가장 가까운 플레이어 바닥 위치 + vOffset
	MapCenter,      // 격자 중앙 + vOffset
	MapLeft,        // (격자 왼쪽 끝 + vOffset.fX, 격자 세로 중앙 + vOffset.fY)
	MapRight,       // (격자 오른쪽 끝 − vOffset.fX, 격자 세로 중앙 + vOffset.fY)
	MapRandomSide,  // MapLeft / MapRight 중 방의 난수로 하나
	Self,			// 자신의 기준, 예를들면 보스 현재 위치 + 오프셋으로 장판을 생성 하는 등
	SelfRandom,			// 보스 위치 + 원 안의 무작위 점. vOffset.fX = 반지름 (정규화 바닥 공간, 화면에서 원으로 보임). 방의 난수
						// vOffset.fY > 0 이면 이 패턴에서 최근에 고른 점들과 이만큼(정규화) 떨어지게 다시 뽑음 (여러 번 뽑아 가장 먼 점)
	SelfTowardCenter,	// 보스 위치 + (vOffset.fX × 맵 가운데 쪽 부호, vOffset.fY). 벽 쪽에 선 보스의 "앞"
	OppositeSide,		// 보스 반대편 벽 (벽 끝에서 vOffset.fX 안쪽, 보스 y + vOffset.fY). 가로지르기의 끝점
	RandomSideAtPlayer,	// 왼쪽/오른쪽 벽 중 난수 하나 (벽 끝에서 vOffset.fX 안쪽), y = 가장 가까운 플레이어 y + vOffset.fY
	NearestPlayerRandomSide,	// 가장 가까운 플레이어 + (±vOffset.fX 중 난수, vOffset.fY). 플레이어 옆으로 순간이동
	SelfAtPlayerDepth,	// (보스 x + vOffset.fX, 가장 가까운 플레이어 y + vOffset.fY). 선 자리에서 깊이만 맞춤. 플레이어가 없으면 보스 y
	MapRandom,			// 격자 안 막히지 않은 무작위 점. vOffset.fX = 격자 끝에서 띄울 여백 (월드). 방의 난수
						// vOffset.fY > 0 이면 이 패턴에서 최근에 고른 점들과 이만큼(정규화) 떨어지게 다시 뽑음 (SelfRandom 과 같은 기록)
	END
};

struct MOVE_TARGET
{
	MOVE_ANCHOR eAnchor{ MOVE_ANCHOR::World };
	VEC2        vOffset{};
};

struct TELEPORT_ACTION
{
	MOVE_TARGET tTarget;
	bool        isIgnoreGrid{ false };     // true = 막힌 칸·격자 밖이어도 옮김 (맵 밖에서 나타나는 가로지르기)
};
struct CHASE_ACTION
{
	float fSpeed{ 0.f };
	float fStopDist{ 0.f };
	uint32_t iDurationMs{ 0 }; // 0 = 패턴 끝까지
};
struct MOVE_TO_ACTION
{
	MOVE_TARGET tTarget;
	float fSpeed{ 0.f };
	uint32_t iDurationMs{ 0 }; // 도착하거나 Duration이 끝나면 멈춤
	bool isIgnoreGrid{ false }; // true = 격자 충돌 없이 곧게 (맵 밖에서 맵 밖으로 가로지르기)
};
struct STOP_MOVE_ACTION {};

// 난수 대기: 이 액션 뒤의 시간표 전체를 [iMinMs, iMaxMs] 중 방의 난수만큼 늦춤 (사라진 뒤 숨어 있는 시간 등)
struct WAIT_RANDOM_ACTION
{
	uint32_t iMinMs{ 0 };
	uint32_t iMaxMs{ 0 };
};
#pragma endregion

///////////////////
// Hazard Action //
///////////////////
#pragma region About Hazard
struct SPAWN_HAZARD_ACTION
{
	std::string strPresetId;
	MOVE_TARGET tPos;                            // 중심 (Line은 시작점). eTrack이 None일 때만 쓴다
	MOVE_TARGET tTarget;                         // Line 끝점, Sector 바라볼 곳
	uint8_t		iVisibleMask{ VISIBLE_ALL };

	HAZARD_TRACK eTrack{ HAZARD_TRACK::None };   // Player = 가장 가까운 플레이어를 따라감, Boss = 보스를 따라감
	MOVE_TARGET  tSource;                        // 연출 투사체 출발점 (보통 Self + 오프셋)
	float        fSourceHeight{ 0.f };

	// 무작위 줄 : iLaneCount > 0 이면 위치의 깊이(y)를 격자를 iLaneCount 줄로 나눈 것 중 하나의 가운데로 바꿈.
	// 같은 iLaneGroup(> 0) 의 생성은 같은 줄 (처음 생길 때 방의 난수로 고르고, 바로 앞 줄은 피함). 패턴 문서 row 의 randomLanes 가 채움
	uint32_t	iLaneGroup{ 0 };
	uint8_t		iLaneCount{ 0 };
};
#pragma endregion

// 맵(격자) 전체에 같은 장판을 촘촘히 깔고, 보스 깊이(y) 둘레 띠만 비움 (가로지르기가 지나간 줄 = 안전지대). 모두 같은 틱에 생겨 한 번에 터짐
struct FILL_HAZARD_ACTION
{
	std::string strPresetId;
	float       fSpacing{ 0.f };       // 중심 사이 거리 (정규화 바닥 공간. 깊이는 화면 비율로 줄어듦)
	float       fGapHalfDepth{ 0.f };  // 보스 y에서 첫 줄 중심까지 (월드 깊이). 띠 절반 + 장판 반지름(깊이)이면 띠에 닿지 않음
};

// 기믹 신호 : 이 시각에 보스 기믹 부품들에게 strSignal 을 알림 (IBossGimmick::On_PatternSignal). 패턴 시간표가 기믹을 시작시킬 때
//  예: 가혹한 고통 패턴이 보스가 묶인 뒤 "tether" 를 보내면 줄기 끊기 기믹이 기둥 회차를 시작
struct SIGNAL_ACTION
{
	std::string strSignal;
};

using ACTION_DATA = std::variant<
	LOG_ACTION, TELEPORT_ACTION, CHASE_ACTION,
	MOVE_TO_ACTION, STOP_MOVE_ACTION, SPAWN_HAZARD_ACTION,
	WAIT_RANDOM_ACTION, FILL_HAZARD_ACTION, SIGNAL_ACTION
>;

struct TIMELINE_ACTION
{
	uint32_t iTimeMs{ 0 };
	ACTION_DATA data;
};

struct PATTERN_DATA
{
	std::string strID;
	uint32_t iLengthMs{ 0 };
	std::vector<TIMELINE_ACTION> vecActions;
};

// 실행용
struct TIMED_ACTION  
{
	uint32_t iTick{ 0 };
	ACTION_DATA data;
};

struct COMPILED_PATTERN
{
	std::string strID;
	uint32_t iLengthTicks{ 0 };
	std::vector<TIMED_ACTION> vecActions;
};

// 데이터는 ms 단위
// 실수 변환없이 올림 처리 정수로(iMs + iTickMs - 1)
inline uint32_t Ms_To_Ticks(uint32_t iMs, uint32_t iTickMs) {
	return (iMs + iTickMs - 1) / iTickMs;
}

std::optional<COMPILED_PATTERN> Compile_Pattern(const PATTERN_DATA& tData, uint32_t iTickMs, std::string* pOutError = nullptr);

NS_END
