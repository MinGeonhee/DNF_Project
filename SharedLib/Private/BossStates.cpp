#include "pch.h"
#include "BossStates.h"
#include "FloorSpace.h"
#include <cmath>
#include <cfloat>
#include <algorithm>

NS_BEGIN(Shared)

namespace
{
	// 액션 기간 -> 이동 부품의 끝틱, 0 = 패턴이 끝나거나 다른 명령이 올떄까지
	uint32_t Make_EndTick(uint32_t iNowTick, uint32_t iDurationMs, uint32_t iTickMs)
	{
		if (iDurationMs == 0)
			return 0;

		return iNowTick + Ms_To_Ticks(iDurationMs, iTickMs);
	}

	// vTarget 에서 가까운 칸 가운데부터 보며, 발밑 박스가 막히지 않는 첫 자리 (격자 안). 없으면 nullopt
	std::optional<VEC2> Find_NearestFree(VEC2 vTarget, VEC2 vFootSize, const CTileGrid& grid)
	{
		const float	fTile	= grid.Get_TileSize();
		const VEC2	vOrigin	= grid.Get_Origin();
		std::optional<VEC2> optBest;
		float fBestDistSq = FLT_MAX;
		for (int32_t y = 0; y < grid.Get_Height(); ++y)
		{
			for (int32_t x = 0; x < grid.Get_Width(); ++x)
			{
				const VEC2 vCenter{ vOrigin.fX + (static_cast<float>(x) + 0.5f) * fTile, vOrigin.fY + (static_cast<float>(y) + 0.5f) * fTile };
				const VEC2 vDiff = vCenter - vTarget;
				const float fDistSq = vDiff.Dot(vDiff);
				if (fDistSq >= fBestDistSq)
					continue;
				const AABB2 tBox{ vCenter - vFootSize * 0.5f, vCenter + vFootSize * 0.5f };
				if (Is_BoxBlocked(tBox, grid))
					continue;
				fBestDistSq = fDistSq;
				optBest = vCenter;
			}
		}
		return optBest;
	}

	std::optional<VEC2> Resolve_Target(MOVE_TARGET tTarget, BOSS_CONTEXT& tContext)
	{
		const CTileGrid& grid = *tContext.Input.pGrid;
		float fGridLeft = grid.Get_Origin().fX;
		float fGridRight = fGridLeft + grid.Get_Width() * grid.Get_TileSize();
		float fGridTop = grid.Get_Origin().fY;
		float fGridHeightCenter = fGridTop + grid.Get_Height() * grid.Get_TileSize() * 0.5f;
		VEC2 vLeft = { fGridLeft + tTarget.vOffset.fX, fGridHeightCenter + tTarget.vOffset.fY };
		VEC2 vRight = { fGridRight - tTarget.vOffset.fX, fGridHeightCenter + tTarget.vOffset.fY };
		switch (tTarget.eAnchor)
		{
		case MOVE_ANCHOR::World:
			return tTarget.vOffset;
		case MOVE_ANCHOR::NearestPlayer: {
			std::optional<NEAREST_PLAYER> find = Find_NearestPlayer(tContext.Input, tContext.Runtime.vPos);
			if (find == std::nullopt)
				return std::nullopt;
			else
				return find->vPos + tTarget.vOffset;
		}
		case MOVE_ANCHOR::MapCenter:
			return VEC2{ (fGridLeft + fGridRight) * 0.5f, fGridHeightCenter } + tTarget.vOffset;
		case MOVE_ANCHOR::MapLeft:
			return vLeft;
		case MOVE_ANCHOR::MapRight:
			return vRight;
		case MOVE_ANCHOR::MapRandomSide: {
			bool left = std::uniform_int_distribution<int>(0, 1)(tContext.Rng);
			if (left)
				return vLeft;
			else
				return vRight;
		}
		case MOVE_ANCHOR::Self: {
			return tContext.Runtime.vPos + tTarget.vOffset;
		}
		case MOVE_ANCHOR::SelfRandom: {
			// 원 안에 고르게: 반지름은 sqrt(난수)로 (가운데로 몰리지 않게)
			// 최근 점들과 vOffset.fY 이상 떨어진 점이 나올 때까지 여러 번 뽑고, 끝내 없으면 가장 먼 점 (정규화 공간 거리)
			constexpr int		TRY_COUNT		= 64;
			constexpr size_t	RECENT_COUNT	= 4;
			std::uniform_real_distribution<float> dist01(0.f, 1.f);
			std::vector<VEC2>& vecRecent = tContext.Runtime.vecRecentRandom;
			VEC2 vBest{};
			float fBestDist = -1.f;
			for (int iTry = 0; iTry < TRY_COUNT; ++iTry)
			{
				// 뒤 절반은 범위를 조금 넓혀 뽑음 (보스가 움직여 범위가 좁아졌을 때도 겹치지 않는 자리를 찾게)
				const float fArea = tTarget.vOffset.fX * (iTry < TRY_COUNT / 2 ? 1.f : 1.3f);
				const float fRadius = fArea * std::sqrt(dist01(tContext.Rng));
				const float fAngle = dist01(tContext.Rng) * PI * 2.f;
				const VEC2 vCandidate = tContext.Runtime.vPos + From_FloorSpace(VEC2{ std::cos(fAngle) * fRadius, std::sin(fAngle) * fRadius });

				float fMinDist = FLT_MAX;
				for (const VEC2& vOther : vecRecent)
				{
					const VEC2 vDiff = To_FloorSpace(vCandidate - vOther);
					fMinDist = (std::min)(fMinDist, std::sqrt(vDiff.Dot(vDiff)));
				}
				if (fMinDist > fBestDist)
				{
					fBestDist = fMinDist;
					vBest = vCandidate;
				}
				if (tTarget.vOffset.fY <= 0.f || fMinDist >= tTarget.vOffset.fY)
					break;
			}
			vecRecent.push_back(vBest);
			if (vecRecent.size() > RECENT_COUNT)
				vecRecent.erase(vecRecent.begin());
			return vBest;
		}
		case MOVE_ANCHOR::MapRandom: {
			// 격자 안 (끝에서 vOffset.fX 여백) 고르게, 막힌 칸은 다시 뽑음. 최근 점과 vOffset.fY(정규화) 이상 떨어진 점이 나올 때까지,
			// 끝내 없으면 가장 먼 점 (SelfRandom 과 같은 규칙, 같은 기록 vecRecentRandom)
			constexpr int		TRY_COUNT		= 64;
			constexpr size_t	RECENT_COUNT	= 8;		// 맵 전체에 빼곡히 흩뿌리는 패턴이라 SelfRandom 보다 길게 기억
			const float fMargin = tTarget.vOffset.fX;
			const float fGridBottom = fGridTop + grid.Get_Height() * grid.Get_TileSize();
			std::uniform_real_distribution<float> distX(fGridLeft + fMargin, (std::max)(fGridLeft + fMargin, fGridRight - fMargin));
			std::uniform_real_distribution<float> distY(fGridTop + fMargin * FLOOR_DEPTH_SCALE, (std::max)(fGridTop + fMargin * FLOOR_DEPTH_SCALE, fGridBottom - fMargin * FLOOR_DEPTH_SCALE));
			std::vector<VEC2>& vecRecent = tContext.Runtime.vecRecentRandom;
			std::optional<VEC2> optBest;
			float fBestDist = -1.f;
			for (int iTry = 0; iTry < TRY_COUNT; ++iTry)
			{
				const VEC2 vCandidate{ distX(tContext.Rng), distY(tContext.Rng) };
				if (grid.Is_BlockedAt(vCandidate))
					continue;
				float fMinDist = FLT_MAX;
				for (const VEC2& vOther : vecRecent)
				{
					const VEC2 vDiff = To_FloorSpace(vCandidate - vOther);
					fMinDist = (std::min)(fMinDist, std::sqrt(vDiff.Dot(vDiff)));
				}
				if (fMinDist > fBestDist)
				{
					fBestDist = fMinDist;
					optBest = vCandidate;
				}
				if (tTarget.vOffset.fY <= 0.f || fMinDist >= tTarget.vOffset.fY)
					break;
			}
			if (!optBest)
				return std::nullopt;		// 격자가 거의 다 막힘 : 이번 장판은 건너뜀 (로그)
			vecRecent.push_back(*optBest);
			if (vecRecent.size() > RECENT_COUNT)
				vecRecent.erase(vecRecent.begin());
			return optBest;
		}
		case MOVE_ANCHOR::SelfTowardCenter: {
			const float fSign = tContext.Runtime.vPos.fX <= (fGridLeft + fGridRight) * 0.5f ? 1.f : -1.f;
			return tContext.Runtime.vPos + VEC2{ tTarget.vOffset.fX * fSign, tTarget.vOffset.fY };
		}
		case MOVE_ANCHOR::OppositeSide: {
			const bool isOnLeft = tContext.Runtime.vPos.fX <= (fGridLeft + fGridRight) * 0.5f;
			const float fX = isOnLeft ? fGridRight - tTarget.vOffset.fX : fGridLeft + tTarget.vOffset.fX;
			return VEC2{ fX, tContext.Runtime.vPos.fY + tTarget.vOffset.fY };
		}
		case MOVE_ANCHOR::RandomSideAtPlayer: {
			std::optional<NEAREST_PLAYER> find = Find_NearestPlayer(tContext.Input, tContext.Runtime.vPos);
			const float fY = (find ? find->vPos.fY : fGridHeightCenter) + tTarget.vOffset.fY;
			const bool isLeft = std::uniform_int_distribution<int>(0, 1)(tContext.Rng) == 1;
			return VEC2{ isLeft ? vLeft.fX : vRight.fX, fY };
		}
		case MOVE_ANCHOR::SelfAtPlayerDepth: {
			std::optional<NEAREST_PLAYER> find = Find_NearestPlayer(tContext.Input, tContext.Runtime.vPos);
			const float fY = find ? find->vPos.fY : tContext.Runtime.vPos.fY;
			return VEC2{ tContext.Runtime.vPos.fX + tTarget.vOffset.fX, fY + tTarget.vOffset.fY };
		}
		case MOVE_ANCHOR::NearestPlayerRandomSide: {
			std::optional<NEAREST_PLAYER> find = Find_NearestPlayer(tContext.Input, tContext.Runtime.vPos);
			if (find == std::nullopt)
				return std::nullopt;
			const bool isLeft = std::uniform_int_distribution<int>(0, 1)(tContext.Rng) == 1;
			VEC2 vResult = find->vPos + VEC2{ isLeft ? -tTarget.vOffset.fX : tTarget.vOffset.fX, tTarget.vOffset.fY };
			// 고른 쪽이 격자 밖이면 반대쪽 (벽에 붙은 플레이어 옆으로 갈 때 순간이동이 취소되지 않게)
			const float fHalfFoot = tContext.Runtime.vFootSize.fX * 0.5f;
			if (vResult.fX - fHalfFoot < fGridLeft || vResult.fX + fHalfFoot > fGridRight)
				vResult.fX = find->vPos.fX + (isLeft ? tTarget.vOffset.fX : -tTarget.vOffset.fX);
			return vResult;
		}
		default:
			break;
		}

		assert(false && "Resolve_Target, unknown state");
		return std::nullopt;
	}

	// tContext가 멤버변수인데 어떻게 const 함수에서 수정이 가능한걸까?
	// const가 멤버변수 수정을 막는건 맞지만, 해당 변수 타입이 참조라면 참조 대상까지 const가 되지 않는다.
	struct ACTION_EXECUTOR
	{
		BOSS_CONTEXT& tContext;

		void operator()(const LOG_ACTION& tLog) const { tContext.vecOutEvents.push_back(LOG_EVENT{ tLog.strText }); }
		void operator()(const TELEPORT_ACTION& tTeleport) const {
			std::optional<VEC2> result = Resolve_Target(tTeleport.tTarget, tContext);
			if (result == std::nullopt)
			{
				// 목표가 없어도(플레이어 없음 등) 제자리에서 나타남 : 사라짐 클립 뒤 클라가 숨은 채로 남지 않게
				tContext.vecOutEvents.push_back(LOG_EVENT{ "teleport no target, appear in place" });
				result = tContext.Runtime.vPos;
			}
			AABB2 tBox{
				VEC2{ *result - tContext.Runtime.vFootSize * 0.5f},
				VEC2{*result + tContext.Runtime.vFootSize * 0.5f} };

			if (!tTeleport.isIgnoreGrid && Is_BoxBlocked(tBox, *tContext.Input.pGrid))
			{
				// 막힌 칸·격자 밖(벽에 붙은 플레이어 옆 등) : 칸 가운데를 가까운 순서로 보며 발밑이 막히지 않는 첫 자리
				const std::optional<VEC2> optFree = Find_NearestFree(*result, tContext.Runtime.vFootSize, *tContext.Input.pGrid);
				tContext.vecOutEvents.push_back(LOG_EVENT{
					"teleport blocked, moved to nearest free. pos: " + std::to_string(result->fX) + ", " + std::to_string(result->fY) });
				result = optFree.value_or(tContext.Runtime.vPos);
			}
			tContext.Runtime.vPos = *result;
			tContext.Runtime.Mover.Stop();
			tContext.vecOutEvents.push_back(BOSS_TELEPORTED_EVENT{ *result });
		}
		void operator()(const CHASE_ACTION& tChase) const {
			tContext.Runtime.Mover.Order(MOVE_ORDER{
				MOVE_GOAL::ChaseNearest, {},
				tChase.fSpeed,
				tChase.fStopDist,
				Make_EndTick(tContext.Input.iTick, tChase.iDurationMs, tContext.Runtime.iTickMs) });
		}
		void operator()(const MOVE_TO_ACTION& tMoveTo) const {
			std::optional<VEC2> result = Resolve_Target(tMoveTo.tTarget, tContext);
			if (result == std::nullopt)
			{
				tContext.vecOutEvents.push_back(LOG_EVENT{ "move to action skipped,  no target" });
				return;
			}
			tContext.Runtime.Mover.Order(MOVE_ORDER{
				MOVE_GOAL::MoveTo,
				*result,
				tMoveTo.fSpeed,
				0,
				Make_EndTick(tContext.Input.iTick, tMoveTo.iDurationMs, tContext.Runtime.iTickMs),
				tMoveTo.isIgnoreGrid });
		}
		void operator()(const STOP_MOVE_ACTION&) const { tContext.Runtime.Mover.Stop(); }
		void operator()(const FILL_HAZARD_ACTION& tFill) const {
			// 보스 y 둘레 띠를 비우고 위아래로 줄을 쌓음. 열은 격자 왼쪽부터 같은 간격. 막힌 칸 위 자리는 건너뜀
			const CTileGrid& grid = *tContext.Input.pGrid;
			const float fLeft	= grid.Get_Origin().fX;
			const float fRight	= fLeft + grid.Get_Width() * grid.Get_TileSize();
			const float fTop	= grid.Get_Origin().fY;
			const float fBottom	= fTop + grid.Get_Height() * grid.Get_TileSize();
			const float fStepX	= tFill.fSpacing;
			const float fStepY	= From_FloorSpace(VEC2{ 0.f, tFill.fSpacing }).fY;
			const float fBandY	= tContext.Runtime.vPos.fY;

			// 줄 간격은 육각 배치 (간격 × √3/2) : 반 칸 엇갈린 이웃 줄과도 중심 거리가 간격 그대로라 겹치지 않음
			const float fRowStepY = fStepY * 0.8660254f;
			for (float fSign : { -1.f, 1.f })
			{
				int iRow = 0;
				for (float fY = fBandY + fSign * tFill.fGapHalfDepth; fY >= fTop - fRowStepY * 0.5f && fY <= fBottom + fRowStepY * 0.5f; fY += fSign * fRowStepY, ++iRow)
				{
					const float fShiftX = (iRow % 2 == 0) ? 0.f : fStepX * 0.5f;
					for (float fX = fLeft + fStepX * 0.5f + fShiftX; fX < fRight; fX += fStepX)
					{
						const VEC2 vPos{ fX, fY };
						if (grid.Is_BlockedAt(vPos))
							continue;
						HAZARD_SPAWN_REQUEST request{};
						request.strPresetId = tFill.strPresetId;
						request.iOwnerRunId = tContext.Runtime.iCurrentRunId;
						request.vPos = vPos;
						request.vTarget = vPos;
						request.vSourcePos = vPos;
						tContext.vecOutRequests.push_back(request);
					}
				}
			}
		}
		// 기믹에 알리는 것은 CBoss 가 상태 Step 뒤에 한다 (기믹은 상태 밖의 부품)
		void operator()(const SIGNAL_ACTION& tSignal) const { tContext.Runtime.vecSignals.push_back(tSignal.strSignal); }
		void operator()(const WAIT_RANDOM_ACTION& tWait) const {
			const uint32_t iMs = std::uniform_int_distribution<uint32_t>(tWait.iMinMs, tWait.iMaxMs)(tContext.Rng);
			tContext.Runtime.Runner.Add_Delay(Ms_To_Ticks(iMs, tContext.Runtime.iTickMs));
		}
		void operator()(const SPAWN_HAZARD_ACTION& tSpawn) const {
			HAZARD_SPAWN_REQUEST request{};
			request.strPresetId = tSpawn.strPresetId;
			request.iVisibleMask = tSpawn.iVisibleMask;
			request.iOwnerRunId = tContext.Runtime.iCurrentRunId;
			request.eTrack = tSpawn.eTrack;
			request.fSourceHeight = tSpawn.fSourceHeight;

			// 시작 위치: 추적이면 대상 위치, 아니면 tPos
			switch (tSpawn.eTrack)
			{
			case HAZARD_TRACK::Player:
			{
				std::optional<NEAREST_PLAYER> tNearest = Find_NearestPlayer(tContext.Input, tContext.Runtime.vPos);
				if (tNearest == std::nullopt)
				{
					tContext.vecOutEvents.push_back(LOG_EVENT{ "spawn hazard skipped, no track target. preset: " + tSpawn.strPresetId });
					return;
				}
				request.iTrackSlot = tNearest->iSlot;
				request.vPos = tNearest->vPos;
			} break;
			case HAZARD_TRACK::Boss:
				request.vPos = tContext.Runtime.vPos;
				break;
			case HAZARD_TRACK::None:
			{
				std::optional<VEC2> vPos = Resolve_Target(tSpawn.tPos, tContext);
				if (vPos == std::nullopt)
				{
					tContext.vecOutEvents.push_back(LOG_EVENT{ "spawn hazard skipped, no position. preset: " + tSpawn.strPresetId });
					return;
				}
				request.vPos = *vPos;
			} break;
			}

			// 무작위 줄 : 같은 묶음은 같은 줄 (처음 생길 때 고름). 줄 가운데 깊이로 옮김
			if (tSpawn.iLaneCount > 0 && tSpawn.eTrack == HAZARD_TRACK::None)
			{
				std::vector<std::pair<uint32_t, int32_t>>& vecGroups = tContext.Runtime.vecLaneGroups;
				auto iter = std::find_if(vecGroups.begin(), vecGroups.end(), [&](const auto& tPair) { return tPair.first == tSpawn.iLaneGroup; });
				int32_t iLane = 0;
				if (iter != vecGroups.end() && tSpawn.iLaneGroup != 0)
					iLane = iter->second;
				else
				{
					// 최근 고른 줄(최대 3개, 줄 수 - 1 이하)은 빼고 남은 줄 중 하나 : 여러 줄이 동시에 진행돼도 같은 줄에 겹치지 않게
					const int32_t iCount = static_cast<int32_t>(tSpawn.iLaneCount);
					std::vector<int32_t>& vecRecent = tContext.Runtime.vecRecentLanes;
					const size_t iAvoid = (std::min)(static_cast<size_t>(3), static_cast<size_t>(iCount - 1));
					while (vecRecent.size() > iAvoid)
						vecRecent.erase(vecRecent.begin());
					std::vector<int32_t> vecFree;
					for (int32_t i = 0; i < iCount; ++i)
						if (std::find(vecRecent.begin(), vecRecent.end(), i) == vecRecent.end())
							vecFree.push_back(i);
					iLane = vecFree[std::uniform_int_distribution<size_t>(0, vecFree.size() - 1)(tContext.Rng)];
					vecRecent.push_back(iLane);
					if (tSpawn.iLaneGroup != 0)
						vecGroups.push_back({ tSpawn.iLaneGroup, iLane });
				}
				const CTileGrid&	grid		= *tContext.Input.pGrid;
				const float			fLaneDepth	= grid.Get_Height() * grid.Get_TileSize() / static_cast<float>(tSpawn.iLaneCount);
				request.vPos.fY = grid.Get_Origin().fY + fLaneDepth * (static_cast<float>(iLane) + 0.5f);
			}

			// 목표가 없으면 위치로 대신. 모양을 아는 방이 판단한다 (Line은 거부, Sector는 오른쪽)
			request.vTarget = Resolve_Target(tSpawn.tTarget, tContext).value_or(request.vPos);
			request.vSourcePos = Resolve_Target(tSpawn.tSource, tContext).value_or(tContext.Runtime.vPos);
			tContext.vecOutRequests.push_back(request);
		}
	};
}

void CRepositionState::Enter(BOSS_CONTEXT& tCtx)
{
	const BOSS_RUNTIME& runtime = tCtx.Runtime;
	std::uniform_int_distribution<uint32_t> dist(runtime.iRepositionMinTicks, runtime.iRepositionMaxTicks);
	const uint32_t iWaitTicks = dist(tCtx.Rng);
	m_iWaitEndTick = tCtx.Input.iTick + iWaitTicks;

	// 패턴 끝 동작(클라 클립)이 끝날 때까지 서 있다가 걷기 시작 (Step)
	m_iWalkStartTick = tCtx.Input.iTick + runtime.iRecoverTicks;
	m_isWalking = false;
}

std::optional<COMBAT_STATE> CRepositionState::Step(BOSS_CONTEXT& tCtx)
{
	if (!m_isWalking && tCtx.Input.iTick >= m_iWalkStartTick)
	{
		MOVE_ORDER tOrder;
		tOrder.eGoal = MOVE_GOAL::ChaseNearest;
		tOrder.fSpeed = tCtx.Runtime.fWalkSpeed;
		tOrder.fStopDist = tCtx.Runtime.fApproachDist;
		tOrder.iEndTick = 0;
		tCtx.Runtime.Mover.Order(tOrder);
		m_isWalking = true;
	}

	// 기다리는 중
	if (tCtx.Input.iTick < m_iWaitEndTick)
		return std::nullopt;

	// 고를 패턴이 있는가?
	SELECT_CONTEXT select = Make_SelectContext(tCtx);
	std::optional<size_t> result = tCtx.Runtime.Selector->Select(select, tCtx.Rng);
	if (result == std::nullopt)
		return std::nullopt;

	// pattern 번호
	size_t index = tCtx.Runtime.vecEntryToPattern[*result];
	const COMPILED_PATTERN &pattern = tCtx.Runtime.vecPatterns[index];
	tCtx.Runtime.iCurrentRunId = tCtx.Runtime.iNextRunId++;
	tCtx.Runtime.vecRecentRandom.clear();
	tCtx.Runtime.vecLaneGroups.clear();
	tCtx.Runtime.vecRecentLanes.clear();
	tCtx.Runtime.Runner.Start(&pattern, tCtx.Input.iTick);
	tCtx.vecOutEvents.push_back(PATTERN_STARTED_EVENT{ pattern.strID });	
	return COMBAT_STATE::Execute;
}

void CRepositionState::Exit(BOSS_CONTEXT& tCtx)
{
	tCtx.Runtime.Mover.Stop();
}

SELECT_CONTEXT CRepositionState::Make_SelectContext(const BOSS_CONTEXT& tCtx) const
{
	SELECT_CONTEXT select;
	select.fHPRatio = tCtx.Runtime.fHp / tCtx.Runtime.fMaxHp;
	select.iTick = tCtx.Input.iTick;
	std::optional<NEAREST_PLAYER> tNearest = Find_NearestPlayer(tCtx.Input, tCtx.Runtime.vPos);
	select.fNearestPlayerDist = tNearest ? tNearest->fDist : std::numeric_limits<float>::max();
	return select;
}

void CExecuteState::Enter(BOSS_CONTEXT& tCtx)
{
}

std::optional<COMBAT_STATE> CExecuteState::Step(BOSS_CONTEXT& tCtx)
{
	m_vecFired.clear();
	tCtx.Runtime.Runner.Advance(tCtx.Input.iTick, m_vecFired);
	for (const ACTION_DATA* pAction : m_vecFired)
		Execute_Action(*pAction, tCtx);

	if (tCtx.Runtime.Runner.Is_Finished(tCtx.Input.iTick))
	{
		if (const COMPILED_PATTERN* pPattern = tCtx.Runtime.Runner.Get_Pattern())
		{
			tCtx.vecOutEvents.push_back(PATTERN_ENDED_EVENT{ pPattern->strID });
			return COMBAT_STATE::Reposition;
		}
	}
	return std::nullopt;
}

void CExecuteState::Exit(BOSS_CONTEXT& tCtx)
{
	if (tCtx.Runtime.Runner.Is_Finished(tCtx.Input.iTick) == false)
	{
		HAZARD_CANCEL_REQUEST reqeust{};
		reqeust.iOwnerRunId = tCtx.Runtime.iCurrentRunId;
		tCtx.vecOutRequests.push_back(reqeust);
	}

	tCtx.Runtime.Runner.Stop();
	tCtx.Runtime.Mover.Stop();
}

void CExecuteState::Execute_Action(const ACTION_DATA& tAction, BOSS_CONTEXT& tCtx)
{
	std::visit(ACTION_EXECUTOR{ tCtx }, tAction);
}

CCombatState::CCombatState()
{
	m_Inner.Add_State(COMBAT_STATE::Reposition, std::make_unique<CRepositionState>());
	m_Inner.Add_State(COMBAT_STATE::Execute, std::make_unique<CExecuteState>());
}

void CCombatState::Enter(BOSS_CONTEXT& tCtx)
{
	m_Inner.Start(COMBAT_STATE::Reposition, tCtx);
}

std::optional<BOSS_STATE> CCombatState::Step(BOSS_CONTEXT& tCtx)
{
	m_Inner.Step(tCtx);
	return std::nullopt;
}

void CCombatState::Exit(BOSS_CONTEXT& tCtx)
{
	m_Inner.Stop(tCtx);
}

void Execute_HazardSpawn(const SPAWN_HAZARD_ACTION& tSpawn, BOSS_CONTEXT& tCtx, uint32_t iOwnerRunId)
{
	// 패턴 액션과 같은 처리 (위치·추적·무작위 줄). 주인만 바꿈 : 0 = 패턴 무관 (패턴이 끊겨도 취소되지 않음)
	const size_t iBefore = tCtx.vecOutRequests.size();
	ACTION_EXECUTOR{ tCtx }(tSpawn);
	for (size_t i = iBefore; i < tCtx.vecOutRequests.size(); ++i)
		if (HAZARD_SPAWN_REQUEST* pRequest = std::get_if<HAZARD_SPAWN_REQUEST>(&tCtx.vecOutRequests[i]))
			pRequest->iOwnerRunId = iOwnerRunId;
}

NS_END