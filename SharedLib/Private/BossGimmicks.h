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
	// 패턴 시간표의 신호 (SIGNAL_ACTION). 자기 신호가 아니면 무시
	virtual void On_PatternSignal(BOSS_CONTEXT& tCtx, const std::string& strSignal) {}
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

// 줄기 끊기 (피우 가혹한 고통). 규칙은 TETHER_TRIAL_DATA 주석. 패턴 신호로 시작하고, 패턴이 끝나거나 전투가 아니게 되면 멈춤
//  - 기둥·쉴드 구슬은 방의 줍기 물체 (닿으면 깨짐 = 줍기 확정, D37 경로 그대로). 판정은 플레이어 입력 위치로 서버가 한다
class CTetherTrialGimmick final : public IBossGimmick
{
public:
	static constexpr uint32_t	TAG_PILLAR = 0x100;		// + 기둥 번호
	static constexpr uint32_t	TAG_SHIELD = 0x1FF;
	static constexpr size_t		MAX_PILLARS = 32;		// 깬 기둥 비트

	CTetherTrialGimmick(const TETHER_TRIAL_DATA& tData, uint32_t iTickMs);

	void Step(BOSS_CONTEXT& tCtx, bool bActive) override;
	void On_PatternSignal(BOSS_CONTEXT& tCtx, const std::string& strSignal) override;
	void On_PatternEnded(BOSS_CONTEXT& tCtx) override;

	bool		Is_Running() const		{ return m_isRunning; }
	uint8_t		Get_LineMask() const	{ return m_iLineMask; }

private:
	void		Start_Cycle(BOSS_CONTEXT& tCtx);
	void		Handle_Notices(BOSS_CONTEXT& tCtx);
	void		Judge(BOSS_CONTEXT& tCtx);			// 즉사·끊기. 회차 물체를 치움
	void		Clear_Cycle(BOSS_CONTEXT& tCtx);		// 남은 기둥·구슬을 치우고 줄기·쉴드를 없앰
	void		Finish(BOSS_CONTEXT& tCtx);			// 끝 : 치우고 비활성 상태를 알림
	void		Push_State(BOSS_CONTEXT& tCtx) const;
	uint8_t		Get_JoinedMask(const BOSS_CONTEXT& tCtx) const;

	TETHER_TRIAL_DATA	m_tData;
	uint32_t			m_iCycleTicks{ 0 };
	uint32_t			m_iJudgeTicks{ 0 };
	uint32_t			m_iGroggyTicks{ 0 };

	bool				m_isRunning{ false };
	bool				m_isJudged{ false };		// 이번 회차 판정을 마침
	uint32_t			m_iCycle{ 0 };
	uint32_t			m_iCycleStartTick{ 0 };
	VEC2				m_vOrigin{};				// 보스 줄기 원점 (화면 평면). 시작할 때 보스 자리로 고정
	uint8_t				m_iLineMask{ 0 };
	uint8_t				m_iAnchor{ 0xFF };
	uint8_t				m_iTetherMask{ 0 };
	uint8_t				m_iShieldMask{ 0 };
	uint32_t			m_iBrokenMask{ 0 };			// 이번 회차에 깬 기둥
};

NS_END
