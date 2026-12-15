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
};

struct MOVE_TARGET
{
	MOVE_ANCHOR eAnchor{ MOVE_ANCHOR::World };
	VEC2        vOffset{};
};

struct TELEPORT_ACTION
{
	MOVE_TARGET tTarget;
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
};
struct STOP_MOVE_ACTION {};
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
};
#pragma endregion

using ACTION_DATA = std::variant<
	LOG_ACTION, TELEPORT_ACTION, CHASE_ACTION,
	MOVE_TO_ACTION, STOP_MOVE_ACTION, SPAWN_HAZARD_ACTION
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
