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
#include "CTileGrid.h"
#include "SharedMath.h"

NS_BEGIN(Shared)
FD CTileGrid;

// 이동량이 이 값보다 작으면 그 축은 "평행"으로 보고 나누지 않는다
inline constexpr float		PARALLEL_EPSILON = 1e-6f;
// 남은 이동의 길이 제곱이 이 값보다 작으면 더 움직이지 않는다 (길이 0.001 월드 픽셀 미만).
// 제곱과 비교하는 이유: Dot(자기 자신)으로 구하면 제곱근이 필요 없다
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
//  - |fDelta| < PARALLEL_EPSILON 이면 나누지 않는다 (0에 가까운 수로 나누면 t가 폭발하거나 부호가 뒤집힌다).
//      fOrigin이 범위 밖이면 nullopt, 범위 안이면 (-inf, +inf)
//      경계 위(fOrigin == fSlabMin 또는 fSlabMax)는 "밖"으로 본다.
//      벽면에 닿은 채 벽과 나란히 움직이는 것은 파고드는 것이 아니므로 충돌이 아니다.
//      "안"으로 보면 여러 칸으로 이어진 벽을 따라 움직일 때 칸 경계(이웃 칸의 옆면)에 걸려 멈춘다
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

// 격자 스윕 결과: 어느 칸에 닿았는가 + 닿은 지점 (Sweep_Grid 전용)
// RAY_HIT에 칸을 넣지 않는 이유: Raycast_Box, Sweep_Box는 격자를 모르는 함수다
struct GRID_HIT
{
	CELL_COORD tCoord;	// 닿은 막힌 칸 (격자 밖 칸이면 음수이거나 크기 이상일 수 있다)
	RAY_HIT tHit;		// t, 법선. 의미는 Raycast_Box와 같다
};

// vOrigin에서 vDelta만큼 가는 선분이 tBox에 처음 닿는 지점을 돌려준다.
//  - 닿지 않거나, 처음 닿는 t가 [0, 1] 밖이면 nullopt
//  - vNormal은 진입 t를 결정한 축에서 나온다
//  - vOrigin이 이미 tBox 안에서 출발하면(겹침 진입 t < 0) nullopt. 이번 이동을 막지 않는다.
//      끼었을 때 걸어서 빠져나올 수 있게 하기 위함. 밀어내기가 필요하면 별도 함수로 둔다
//  - 면 위에서 박스 쪽으로 들어가면 t = 0에 닿음, 박스 반대쪽으로 떠나면 nullopt
//      ("안에 있는가"를 위치가 아니라 겹침 결과로 판단하기 때문에 이동 방향이 반영된다)
//  - 모서리에 정확히 닿아 x, y의 진입 t가 같으면 x축 면으로 본다 (슬라이드는 y 방향으로 이어진다)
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

// tMover가 vDelta만큼 이동할 때 지나갈 수 있는 영역: 이동 전 박스와 이동 후 박스를 모두 덮는 사각형.
//  - 축마다 따로 min/max를 고른다 (박스 하나를 통째로 고르면 안 된다)
//  - Sweep_Grid의 검사 범위이자 툴의 검사 범위 표시에 같이 쓴다 (두 곳이 항상 같은 범위를 보도록)
inline AABB2 Get_SweepBounds(const AABB2& tMover, VEC2 vDelta)
{
	AABB2 tMoved = tMover.Get_Moved(vDelta);
	return AABB2(
		{ (std::min)(tMoved.vMin.fX, tMover.vMin.fX), (std::min)(tMoved.vMin.fY, tMover.vMin.fY) },
		{ (std::max)(tMoved.vMax.fX, tMover.vMax.fX), (std::max)(tMoved.vMax.fY, tMover.vMax.fY) });
}

// tMover가 vDelta만큼 이동할 때 격자의 막힌 칸 중 가장 먼저 닿는 칸과 지점을 돌려준다.
//  - 검사 대상: Get_CellRange(Get_SweepBounds(...)) 범위 안의 막힌 칸
//  - 범위를 격자 안으로 자르지 않는다. 격자 밖 칸은 Is_Blocked가 막힘으로 답하므로 테두리가 벽이 된다
//  - t가 같은 칸이 여럿이면 먼저 찾은 칸을 유지한다 (더 작을 때만 바꾼다). 순서가 같으면 결과가 같다
//  - 닿는 칸이 없으면 nullopt
std::optional<GRID_HIT>		Sweep_Grid(const AABB2& tMover, VEC2 vDelta, const CTileGrid& Grid);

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
//  - 닿은 지점에서 법선 방향으로 SKIN_WIDTH만큼 떨어져 멈춘다
//      (이동 방향으로 덜 가는 방식은 비스듬히 닿을 때 간격이 줄어든다. 법선 방향이면 각도와 상관없이 같다)
//  - 남은 이동 = (1 - t) × 남은 이동, 이어서 법선 성분을 뺀다: 남은 이동 - (남은 이동 · 법선) × 법선
//  - 최대 MAX_SLIDE_ITERATIONS 회 반복한다. 다 쓰고도 남은 이동은 버린다 (다음 틱에 다시 시도)
//  - 남은 이동의 길이 제곱이 MIN_MOVE_LENGTH_SQ 미만이면 멈춘다
//  - 이동량이 0이어도 tBox는 tMover 그대로 채워진다
//  - 호출하는 쪽은 Is_Hit()으로 "벽에 부딪혔는가"를, vNormals로 "어느 쪽 벽인가"를 안다
MOVE_RESULT					Move_WithSlide(const AABB2& tMover, VEC2 vDelta, const CTileGrid& Grid);

// 순간이동 도착지를 검사하는 함수
bool Is_BoxBlocked(const AABB2& tBox, const CTileGrid& Grid);

NS_END
