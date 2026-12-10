#pragma once

// [SharedLib] 엔진을 모른다. 표준 라이브러리만 쓴다.
// 바닥 평면 충돌: 슬랩 테스트 → 레이 대 박스 → 박스 스윕 → 격자 스윕 → 이동과 슬라이드.
// 모든 함수는 상태가 없다. 같은 입력이면 항상 같은 결과.
// 각 단계는 앞 단계 함수만 쓴다. 단계 순서대로 구현·테스트한다.
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include <array>
#include <cmath>
#include <limits>
#include <algorithm>
#include "SharedMath.h"

NS_BEGIN(Shared)
FD CTileGrid;

// 이동량이 이 값보다 작으면 그 축은 "평행"으로 보고 나누지 않는다
inline constexpr float		PARALLEL_EPSILON = 1e-6f;
inline constexpr float		MIN_MOVE_LENGTH_SQ = 1e-6f;
// 벽에 닿았을 때 벽 앞에 남기는 여유 (월드 픽셀). 다음 틱에 벽 안으로 판정되는 것을 막는다
inline constexpr float		SKIN_WIDTH = 0.01f;
// 한 번의 이동에서 벽에 부딪혀 미끄러지는 최대 횟수
inline constexpr int32_t	MAX_SLIDE_ITERATIONS = 3;

// ---------------------------------------------------------------------
// 1단계: 축 하나의 슬랩 구간
// ---------------------------------------------------------------------

// 레이가 한 축의 띠 [fSlabMin, fSlabMax] 안에 머무는 t 구간.
// 불변식: fEnter <= fExit
struct SLAB_INTERVAL
{
	float		fEnter{ 0.f };
	float		fExit{ 0.f };
};

// fOrigin + t * fDelta 가 [fSlabMin, fSlabMax] 안에 있는 t 구간을 돌려준다.
//  - |fDelta| < PARALLEL_EPSILON 이면 나누지 않는다.
//      fOrigin이 범위 밖이면 nullopt, 범위 안이면 (-inf, +inf)
//  - 그 외에는 두 경계로 구한 t 중 작은 쪽이 fEnter, 큰 쪽이 fExit
//  - t를 [0, 1]로 자르지 않는다. 자르는 것은 호출하는 쪽의 몫이다
std::optional<SLAB_INTERVAL>	Compute_SlabInterval(float fOrigin, float fDelta, float fSlabMin, float fSlabMax);

// ---------------------------------------------------------------------
// 2단계: 레이(선분) 대 박스
// ---------------------------------------------------------------------

struct RAY_HIT
{
	float		fT{ 0.f };	// [0, 1]. 이동량의 몇 배 지점에서 처음 닿았는가
	VEC2		vNormal;	// 닿은 면의 바깥 방향 단위 법선. (+-1, 0) 또는 (0, +-1)
};

// vOrigin에서 vDelta만큼 가는 선분이 tBox에 처음 닿는 지점을 돌려준다.
//  - 닿지 않거나, 처음 닿는 t가 [0, 1] 밖이면 nullopt
//  - vNormal은 진입 t를 결정한 축에서 나온다
//  - [결정 필요] vOrigin이 이미 tBox 안에 있을 때 무엇을 돌려줄 것인가
//		==> std::nullopt를 반환하고 다른곳에서 보정
//  - [결정 필요] 모서리에 정확히 닿아 x, y의 진입 t가 같을 때 법선을 어느 축으로 할 것인가
//		==> x축
std::optional<RAY_HIT>		Raycast_Box(VEC2 vOrigin, VEC2 vDelta, const AABB2& tBox);

// ---------------------------------------------------------------------
// 3단계: 박스 스윕
// ---------------------------------------------------------------------

// tMover가 vDelta만큼 이동할 때 tObstacle에 처음 닿는 지점을 돌려준다.
//  - 반환값의 의미는 Raycast_Box와 같다
//  - tMover의 크기는 tObstacle 쪽으로 옮겨서 처리한다 (민코프스키 합)
std::optional<RAY_HIT>		Sweep_Box(const AABB2& tMover, VEC2 vDelta, const AABB2& tObstacle);

// ---------------------------------------------------------------------
// 4단계: 격자 스윕
// ---------------------------------------------------------------------

// tMover가 vDelta만큼 이동할 때 격자의 막힌 칸 중 가장 먼저 닿는 지점을 돌려준다.
//  - 검사 대상은 이동 전과 이동 후의 tMover를 모두 덮는 범위 안의 막힌 칸뿐이다
//  - 반환값의 의미는 Raycast_Box와 같다
std::optional<RAY_HIT>		Sweep_Grid(const AABB2& tMover, VEC2 vDelta, const CTileGrid& Grid);

// ---------------------------------------------------------------------
// 5단계: 이동과 슬라이드
// ---------------------------------------------------------------------

struct MOVE_RESULT
{
	AABB2											tBox;			// 이동 후 발밑 박스
	std::array<VEC2, MAX_SLIDE_ITERATIONS>			vNormals{};		// 반복마다 부딪힌 면의 법선
	std::array<VEC2, MAX_SLIDE_ITERATIONS>			vContacts{};	// 반복마다 닿아서 멈춘 박스 중심 (툴 경로 표시·디버그용)
	int32_t											iHitCount{ 0 };	// 위 두 배열 중 유효한 개수

	bool		Is_Hit() const { return iHitCount > 0; }
};

// tMover를 vDelta만큼 이동시키되, 막힌 칸에 닿으면 남은 이동을 벽면 방향으로 투영해 이어간다.
//  - 닿은 지점에서 SKIN_WIDTH만큼 떨어져 멈춘다
//  - 최대 MAX_SLIDE_ITERATIONS 회 반복한다
//  - 호출하는 쪽은 Is_Hit()으로 "벽에 부딪혔는가"를, vNormals로 "어느 쪽 벽인가"를 안다
MOVE_RESULT					Move_WithSlide(const AABB2& tMover, VEC2 vDelta, const CTileGrid& Grid);
NS_END
