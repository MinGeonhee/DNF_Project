#pragma once
#include <cstdint>
#include <algorithm>
#include <cmath>
#include "Collision.h"
#include "CTileGrid.h"
#include "BossTypes.h"
#include "RoomTypes.h"
#include "SharedMath.h"

NS_BEGIN(Shared)

enum class MOVE_GOAL : uint8_t
{
	None,
	ChaseNearest,
	MoveTo
};

struct MOVE_ORDER
{
	MOVE_GOAL   eGoal{ MOVE_GOAL::None };
	VEC2        vTarget{};              // MoveTo일 때만
	float       fSpeed{ 0.f };          // 초당 월드 픽셀
	float       fStopDist{ 0.f };       // 목표와 이 거리 안이면 멈춤
	uint32_t    iEndTick{ 0 };          // 이 틱이 되면 멈춤. 0 = 제한 없음
	bool        isIgnoreGrid{ false };  // true = 격자 충돌 없이 곧게 (맵 밖 가로지르기)
};

class CBossMover
{
public:
	void    Order(const MOVE_ORDER& tOrder) { m_tOrder = tOrder; }
	void    Stop() { m_tOrder = MOVE_ORDER{}; }
	bool    Is_Moving() const { return m_tOrder.eGoal != MOVE_GOAL::None; }

	// 이번 틱 이동. 벽은 Move_WithSlide로 처리
	void    Step(VEC2& vPos, VEC2 vFootSize,
		float fTickSec, const BOSS_STEP_INPUT& tInput);

private:
	MOVE_ORDER  m_tOrder{};
};

NS_END