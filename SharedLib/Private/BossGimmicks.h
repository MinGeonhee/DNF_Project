#pragma once
#include "CBoss.h"

NS_BEGIN(Shared)

// 보스 기믹 부품 (D28 조합, D38). 보스마다 데이터에 있는 것만 만든다
//  - 패턴과 별개로 매 틱 돈다. 물체는 방에 요청하고, 결과는 BOSS_STEP_INPUT::pNotices로 받는다
class IBossGimmick
{
public:
	virtual ~IBossGimmick() = default;

	// bActive = 보스가 전투 중. 아니면(그로기·사망) 새로 만들지 않고 결과만 받는다
	virtual void Step(BOSS_CONTEXT& tCtx, bool bActive) = 0;
	// 이번 Step 에 패턴이 시작됨 (CBoss 가 상태 Step 뒤, 기믹 Step 전에 알림)
	virtual void On_PatternStarted(BOSS_CONTEXT& tCtx, const std::string& strPatternId) {}
	virtual void On_PatternEnded(BOSS_CONTEXT& tCtx) {}
};

// 피우: 주기 HP 흡수 → 구슬 → 놓친 구슬 게이지 → 둔화·연타
class CPainGimmick final : public IBossGimmick
{
public:
	static constexpr uint32_t   TAG = 1;                // 이 기믹이 만든 구슬 표시 (알림에서 자기 것을 고른다)
	static constexpr const char* GIMMICK_ID = "pain";

	CPainGimmick(const PAIN_GIMMICK_DATA& tData, uint32_t iTickMs);

	void Step(BOSS_CONTEXT& tCtx, bool bActive) override;

	uint32_t Get_Gauge() const { return m_iGauge; }

private:
	void    Handle_Notices(BOSS_CONTEXT& tCtx);
	void    Drain_Players(BOSS_CONTEXT& tCtx);
	VEC2    Pick_Landing(BOSS_CONTEXT& tCtx, VEC2 vPlayerPos);

private:
	PAIN_GIMMICK_DATA       m_tData;
	uint32_t                m_iTickMs{ 0 };
	uint32_t                m_iFirstDelayTicks{ 0 };
	std::optional<uint32_t> m_iNextDrainTick;      // 첫 활성 Step에서 정한다
	uint32_t                m_iGauge{ 0 };
};

// 패턴과 상관없이 전투 내내 주기적으로 장판 (피우 마름모 투사체). 주기·개수·출발점은 AMBIENT_SPAWN_DATA
class CAmbientSpawner final : public IBossGimmick
{
public:
	// vecEntries : 패턴 ID → 분류 (패턴 연동 모드에서 시작한 패턴의 분류를 찾음)
	CAmbientSpawner(const AMBIENT_SPAWN_DATA& tData, uint32_t iTickMs, const std::vector<PATTERN_ENTRY>& vecEntries);

	void Step(BOSS_CONTEXT& tCtx, bool bActive) override;
	void On_PatternStarted(BOSS_CONTEXT& tCtx, const std::string& strPatternId) override;
	void On_PatternEnded(BOSS_CONTEXT& tCtx) override;

private:
	uint32_t	Pick_IntervalTicks(BOSS_CONTEXT& tCtx) const;

private:
	void		Push_Burst(uint32_t iStartTick, BOSS_CONTEXT& tCtx);
	bool		Roll(BOSS_CONTEXT& tCtx) const;

	AMBIENT_SPAWN_DATA			m_tData;
	std::vector<PATTERN_ENTRY>	m_vecEntries;
	uint32_t					m_iTickMs{ 0 };
	std::optional<uint32_t>		m_iNextTick;		// 주기 모드 : 다음 한 무더기 시작 틱 (첫 활성 Step에서 정함)
	std::optional<uint32_t>		m_iRerollTick;		// 패턴 연동 : 같은 패턴 안에서 다시 굴릴 틱 (패턴이 끝나면 비움)
	std::vector<std::pair<uint32_t, uint32_t>>	m_vecPending;	// (생성 틱, 무더기 안 번호)
};

NS_END
