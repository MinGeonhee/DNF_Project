#pragma once
#include <string>
#include <cstdint>
#include <optional>
#include "HazardShape.h"
#include "SharedMath.h"

NS_BEGIN(Shared)

enum class HAZARD_KIND : uint8_t     // 프리셋이 정하는 배치 방식. 판정 모양(HAZARD_SHAPE)으로 바뀐다
{
	Circle,     // → Circle
	Ring,       // → Ring
	Box,        // → Rect (축 정렬)
	Line,       // → Rect (시작·끝점, Make_LineRect)
	Sector,     // → Sector (Make_Sector)
};

// 장판 중심이 무엇을 따라가는가 (D36). 고정 위치는 각 클라가 자기 화면 기준으로 정한다
enum class HAZARD_TRACK : uint8_t
{
	None,       // 생성 위치에 고정
	Player,     // 대상 플레이어 발밑을 따라가다 iTrackMs에 고정
	Boss        // 보스 위치를 따라가다 iTrackMs에 고정
};

enum class HAZARD_FILL : uint8_t     // 클라 그리기 전용. 판정과 무관
{
	None, InsideOut, OutsideIn, Sweep,
	Steady,     // 가운데부터 일정한 속도로 끝까지. 추적 장판이어도 "안쪽 원이 차면 고정" 두 단계로 나누지 않음 (큰 원이 갑자기 빨라지지 않게)
};

inline constexpr float HIT_HEIGHT_UNLIMITED = 100000.f;   // 점프로 못 피함

struct HAZARD_PRESET
{
	std::string strId;
	HAZARD_KIND eKind{ HAZARD_KIND::Circle };

	// 모양 크기 (정규화 공간 단위). 종류에 맞는 것만 쓴다
	float       fRadius{ 0.f };         // Circle, Ring 바깥, Sector
	float       fInnerRadius{ 0.f };    // Ring
	VEC2        vHalfSize{};            // Box
	float       fHalfWidth{ 0.f };      // Line
	float       fHalfAngleDeg{ 0.f };   // Sector

	// 시간
	uint32_t    iWarnMs{ 0 };           // 경고(채움) 시간
	uint32_t    iActiveMs{ 0 };         // 0 = 한 틱 폭발
	uint32_t    iRehitMs{ 0 };          // 0 = 활성 동안 한 번만
	uint32_t	iTrackMs{ 0 };			// 0 = 고정, > 0 이면 이 시간동안 대상 따라가기 (안쪽 원). iWarnMs 이하

	// 판정
	float       fDamage{ 0.f };
	float       fHitHeight{ HIT_HEIGHT_UNLIMITED };   // 플레이어 높이가 이보다 크면 안 맞음 (jumpwarning 계열)

	// 그리기 (판정과 무관. 서버는 쓰지 않는다)
	HAZARD_FILL eFill{ HAZARD_FILL::InsideOut };
	std::string strVisualId;            // 예: "labyrinth_circle", "warningfloor_circle1000". HAZARD_VISUAL_NONE = 경고를 그리지 않음
	std::string strSpawnEffectId;       // 생길 때 그 자리에 재생할 이펙트 (빈 문자열 = 없음)
	std::string strImpactEffectId;      // 경고가 끝나는 순간(터질 때) 재생할 이펙트 (빈 문자열 = 없음)
	std::string strProjectileEffectId;  // 출발 높이가 있는 장판(spawn sourceHeight > 0)이 날아오는 동안 반복할 이펙트. 비면 계산한 마름모
};

inline constexpr const char* HAZARD_VISUAL_NONE = "none";   // 경고 없이 터지는 장판 (이펙트만 보임)

struct COMPILED_HAZARD
{
	HAZARD_PRESET   tData;          // 원본 (크기·대미지·그리기 정보)
	uint32_t        iWarnTicks{ 0 };
	uint32_t        iActiveTicks{ 1 };  // 최소 1 (0ms = 한 틱)
	uint32_t        iRehitTicks{ 0 };
	uint32_t		iTrackTicks{ 0 };
};

struct HAZARD_TARGET
{
	VEC2 vFloorPos{};
	float fRadius{ 0.f };
	float fHeight{ 0.f };
};

enum class HAZARD_PHASE : uint8_t
{
	Warning,
	Active,
	Finished
};

// 추적 장판의 고정 위치. 클라·툴이 장판마다 하나 가진다 (서버는 쓰지 않는다)
struct HAZARD_TRACK_STATE
{
	std::optional<VEC2>	vLockedCenter;
};

// 마름모 같은 연출 투사체의 위치 (판정 없음. 대미지는 장판이 준다)
struct PROJECTILE_POSE
{
	VEC2 vFloorPos{};
	float fHeight{ 0.f };
	VEC2 vFacing{ 1.f, 0.f };       // 바닥 평면 단위 벡터. 화면 회전은 그리는 쪽이 정한다
};

// 매 틱 부른다. 추적 중이면 대상 위치, iTrackTicks가 되면 그 위치로 고정. 추적 0이면 첫 호출에서 고정
VEC2 Update_TrackedCenter(const COMPILED_HAZARD& tHazard, HAZARD_TRACK_STATE& tState, uint32_t iElapsedTicks, VEC2 vTargetFloorPos);
// 추적 중: 출발점 공중에서 중심을 바라봄. 고정 뒤: 충돌 틱(iWarnTicks)에 정확히 도착하도록 보간 (속도 = 거리 / 남은 시간)
PROJECTILE_POSE Get_ProjectilePose(const COMPILED_HAZARD& tHazard, VEC2 vSource, float fSourceHeight, VEC2 vCenterNow, uint32_t iElapsedTicks);
HAZARD_PHASE Get_HazardPhase(const COMPILED_HAZARD& tHazard, uint32_t iElapsedTicks);
bool Is_HitTick(const COMPILED_HAZARD& tHazard, uint32_t iElapsedTicks);
bool Is_HitByHazard(const COMPILED_HAZARD& tHazard, const HAZARD_GEOMETRY& tGeometry,
	uint32_t iElapsedTicks, const HAZARD_TARGET& tTarget);
std::optional<HAZARD_GEOMETRY> Build_HazardGeometry(const HAZARD_PRESET& tPreset, VEC2 vPos, VEC2 vTarget);

NS_END